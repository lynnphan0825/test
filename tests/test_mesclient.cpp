#include <cassert>
#include <cstdio>

#include <QCoreApplication>
#include <QEventLoop>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>

#include "MesClient.h"

namespace {

    class LoopbackMesServer : public QTcpServer {
    public:
        QString mode = QStringLiteral("roundtrip_json"); // "ng_http200" | "xml" | "sfis_fail" | "delay"
        QByteArray storedJson;

        explicit LoopbackMesServer(QObject* parent = nullptr) : QTcpServer(parent) {
            connect(this, &QTcpServer::newConnection, this, [this]() {
                while (QTcpSocket* sock = nextPendingConnection()) {
                    auto* buf = new QByteArray();
                    connect(sock, &QTcpSocket::readyRead, this, [this, sock, buf]() {
                        buf->append(sock->readAll());
                        const int hdrEnd = buf->indexOf("\r\n\r\n");
                        if (hdrEnd < 0) return;

                        const QByteArray hdr = buf->left(hdrEnd);
                        int contentLen = 0;
                        for (const QByteArray& line : hdr.split('\n')) {
                            if (line.toLower().startsWith("content-length:")) {
                                contentLen = line.mid(15).trimmed().toInt();
                            }
                        }
                        const int totalNeeded = hdrEnd + 4 + contentLen;
                        if (buf->size() < totalNeeded) return;

                        const QByteArray body = buf->mid(hdrEnd + 4, contentLen);
                        const bool isGet = hdr.startsWith("GET ");
                        // Drop the request bytes now: sendHttp() below can close the
                        // socket synchronously, and its disconnected handler deletes
                        // buf. Touching buf after sendHttp() would be a use-after-free.
                        buf->clear();

                        auto sendHttp = [sock](const QByteArray& respBody, const char* ct) {
                            QByteArray resp;
                            resp += "HTTP/1.1 200 OK\r\n";
                            resp += QByteArray("Content-Type: ") + ct + "\r\n";
                            resp += "Content-Length: " + QByteArray::number(respBody.size()) + "\r\n";
                            resp += "Connection: close\r\n\r\n";
                            resp += respBody;
                            sock->write(resp);
                            sock->flush();
                            sock->disconnectFromHost();
                            };

                        if (mode == QLatin1String("delay")) {
                            QTimer::singleShot(1500, sock, [sendHttp]() {
                                sendHttp("{\"status\":\"OK\"}", "application/json");
                                });
                        }
                        else if (isGet) {
                            sendHttp(storedJson.isEmpty()
                                ? QByteArray("{\"status\":\"ERROR\",\"error_code\":\"NOT_FOUND\"}")
                                : storedJson,
                                "application/json");
                        }
                        else if (mode == QLatin1String("ng_http200")) {
                            sendHttp(
                                "{\"request_id\":\"r2\",\"machine_id\":\"M1\",\"product_id\":\"P1\","
                                "\"frame_id\":9,\"model_id\":\"m1\",\"model_version\":\"1.0.0\","
                                "\"status\":\"NG\",\"defects\":[{\"class\":\"ocr\",\"confidence\":0.65,\"bbox\":[10,20,30,40]}],"
                                "\"processing_ms\":42,\"error_code\":\"DEFECT\"}",
                                "application/json");
                        }
                        else if (mode == QLatin1String("xml")) {
                            sendHttp(
                                "<MesResponse><request_id>rx</request_id><status>OK</status>"
                                "<processing_ms>12</processing_ms><error_code></error_code></MesResponse>",
                                "application/xml");
                        }
                        else if (mode == QLatin1String("sfis_fail")) {
                            sendHttp("0 Sai ma tram", "text/plain");
                        }
                        else {
                            storedJson = body;
                            sendHttp(body, "application/json");
                        }
                        });
                    connect(sock, &QTcpSocket::disconnected, sock, [sock, buf]() {
                        delete buf;
                        sock->deleteLater();
                        });
                }
                });
        }
    };

    MesResult waitSend(MesClient& client, const MesPayload& p) {
        QEventLoop loop;
        MesResult out;
        bool done = false;
        auto c = QObject::connect(&client, &MesClient::sendFinished, [&](const MesResult& r) {
            out = r;
            done = true;
            loop.quit();
            });
        client.sendInspection(p);
        // An invalid URL finishes synchronously inside sendInspection(), where
        // QEventLoop::quit() would be lost before exec() starts the loop.
        if (!done) loop.exec();
        QObject::disconnect(c);
        return out;
    }

    MesResult waitQuery(MesClient& client, const QString& serial) {
        QEventLoop loop;
        MesResult out;
        bool done = false;
        auto c = QObject::connect(&client, &MesClient::queryFinished, [&](const MesResult& r) {
            out = r;
            done = true;
            loop.quit();
            });
        client.queryInspection(serial);
        if (!done) loop.exec();
        QObject::disconnect(c);
        return out;
    }

}  // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);

    // Missing mes_config.json must leave MES disabled: the default config must
    // never send requests to the fallback URL.
    {
        assert(!MesConfig{}.enabled);
        MesClient fresh;
        assert(!fresh.config().enabled);
        QString err;
        assert(!fresh.loadConfig(QStringLiteral("Z:/no/such/dir/mes_config.json"), &err));
        assert(!fresh.config().enabled);
    }

    LoopbackMesServer server;
    assert(server.listen(QHostAddress::LocalHost, 0));
    const QString url = QStringLiteral("http://127.0.0.1:%1/api/mes/check").arg(server.serverPort());

    MesClient client;
    MesConfig cfg;
    cfg.url = url;
    cfg.device = QStringLiteral("AOI_01");
    cfg.modelId = QStringLiteral("ocr_v1");
    cfg.modelVersion = QStringLiteral("2.1.0");
    cfg.timeoutMs = 500;
    client.setConfig(cfg);

    // 1. Round-trip POST -> GET
    MesPayload p;
    p.requestId = QStringLiteral("req-001");
    p.serial = QStringLiteral("SN_A");
    p.productId = QStringLiteral("PROD_B");
    p.fccId = QStringLiteral("FCC_C");
    p.frameId = 77;
    p.status = QStringLiteral("OK");
    p.processingMs = 88;
    const MesResult postRes = waitSend(client, p);
    assert(postRes.httpOk && postRes.ok);

    const MesResult getRes = waitQuery(client, QStringLiteral("SN_A"));
    assert(getRes.httpOk && getRes.ok);
    assert(getRes.requestId == QLatin1String("req-001"));
    assert(getRes.serial == QLatin1String("SN_A"));
    assert(getRes.productId == QLatin1String("PROD_B"));
    assert(getRes.fccId == QLatin1String("FCC_C"));
    assert(getRes.frameId == 77);
    assert(getRes.modelVersion == QLatin1String("2.1.0"));

    // 2. HTTP 200 + status=NG => httpOk=true BUT ok=false
    server.mode = QStringLiteral("ng_http200");
    const MesResult ngRes = waitSend(client, p);
    assert(ngRes.httpOk == true);
    assert(ngRes.ok == false);
    assert(ngRes.status == QLatin1String("NG"));
    assert(ngRes.defects.size() == 1);
    assert(ngRes.defects[0].defectClass == QLatin1String("ocr"));
    assert(ngRes.defects[0].bbox == QRect(10, 20, 30, 40));

    // 3. XML & SFIS text branches
    server.mode = QStringLiteral("xml");
    assert(waitSend(client, p).ok == true);

    server.mode = QStringLiteral("sfis_fail");
    const MesResult sfisRes = waitSend(client, p);
    assert(sfisRes.httpOk && !sfisRes.ok);
    assert(sfisRes.errorCode == QLatin1String("Sai ma tram"));

    // 4. Timeout test
    server.mode = QStringLiteral("delay");
    const MesResult toRes = waitSend(client, p);
    assert(toRes.timedOut && !toRes.ok);

    // 5. Invalid URL host check
    cfg.url = QStringLiteral("http:///missing-host");
    client.setConfig(cfg);
    const MesResult badUrlRes = waitSend(client, p);
    assert(badUrlRes.networkError && !badUrlRes.ok);

    std::printf("test_mesclient PASSED\n");
    return 0;
}