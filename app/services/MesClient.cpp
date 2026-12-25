#include "MesClient.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <QUuid>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#ifndef QT_NO_SSL
#include <QSslError>
#include <QSslSocket>
#endif

#include "AppLogger.h"

namespace {

    bool isValidHttpUrl(const QUrl& u) {
        if (!u.isValid() || u.scheme().isEmpty()) return false;
        const QString scheme = u.scheme().toLower();
        if (scheme == QLatin1String("http") || scheme == QLatin1String("https")) {
            return !u.host().trimmed().isEmpty();
        }
        return false;
    }

    bool isZeroOrEmptyErrorCode(const QString& code) {
        const QString c = code.trimmed();
        return c.isEmpty()
            || c == QLatin1String("0")
            || c.compare(QLatin1String("NONE"), Qt::CaseInsensitive) == 0
            || c.compare(QLatin1String("OK"), Qt::CaseInsensitive) == 0;
    }

}  // namespace

MesClient::MesClient(QObject* parent)
    : QObject(parent)
    , nam_(new QNetworkAccessManager(this)) {
#ifndef QT_NO_SSL
    AppLogger::instance().info(
        QStringLiteral("[MES] Qt SSL support: %1").arg(QSslSocket::supportsSsl() ? "yes" : "no"));
#endif
}

bool MesClient::loadConfig(const QString& path, QString* errorOut) {
    if (path.isEmpty()) {
        if (errorOut) *errorOut = QStringLiteral("mes_config.json path is empty");
        return false;
    }

    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        const QString err = QStringLiteral("Cannot open MES config %1: %2").arg(path, f.errorString());
        if (errorOut) *errorOut = err;
        return false;
    }

    QJsonParseError parseErr{};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &parseErr);
    if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
        const QString err = QStringLiteral("Invalid JSON in %1: %2").arg(path, parseErr.errorString());
        if (errorOut) *errorOut = err;
        return false;
    }

    const QJsonObject obj = doc.object();
    MesConfig next;
    next.configPath = path;
    next.enabled = obj.value(QStringLiteral("enabled")).toBool(true);
    next.sendOnPassOnly = obj.value(QStringLiteral("sendOnPassOnly")).toBool(true);
    next.failOnMesReject = obj.value(QStringLiteral("failOnMesReject")).toBool(true);
    next.ignoreSslErrors = obj.value(QStringLiteral("ignoreSslErrors")).toBool(false);
    next.url = obj.value(QStringLiteral("url")).toString().trimmed();
    next.queryUrl = obj.value(QStringLiteral("queryUrl")).toString().trimmed();
    next.payloadFormat = obj.value(QStringLiteral("payloadFormat")).toString(QStringLiteral("json")).trimmed().toLower();
    next.timeoutMs = qMax(500, obj.value(QStringLiteral("timeoutMs")).toInt(5000));
    next.programId = obj.value(QStringLiteral("programId")).toString();
    next.device = obj.value(QStringLiteral("device")).toString();
    next.tsp = obj.value(QStringLiteral("tsp")).toString();
    next.modelId = obj.value(QStringLiteral("modelId")).toString(QStringLiteral("aoi_ocr_logo"));
    next.modelVersion = obj.value(QStringLiteral("modelVersion")).toString(QStringLiteral("1.0.0"));
    next.password = obj.value(QStringLiteral("password")).toString();

    if (next.password.isEmpty()) {
        AppLogger::instance().warn(QStringLiteral("[MES] password is empty in %1").arg(path));
    }

    cfg_ = next;
    AppLogger::instance().info(
        QStringLiteral("[MES] config loaded: enabled=%1 format=%2 url=%3 timeout=%4ms")
        .arg(cfg_.enabled ? "true" : "false", cfg_.payloadFormat, cfg_.url)
        .arg(cfg_.timeoutMs));
    emit configLoaded(cfg_);
    return true;
}

QByteArray MesClient::buildBody(const MesPayload& payload, bool maskSecrets, QString* contentTypeOut) const {
    const QString pwd = (maskSecrets && !cfg_.password.isEmpty())
        ? QStringLiteral("******")
        : cfg_.password;
    const QString timestamp = QDateTime::currentDateTime().toString(Qt::ISODate);
    const QString reqId = payload.requestId.isEmpty()
        ? QUuid::createUuid().toString(QUuid::WithoutBraces)
        : payload.requestId;
    const QString machineId = payload.machineId.isEmpty() ? cfg_.device : payload.machineId;
    const QString modelId = payload.modelId.isEmpty() ? cfg_.modelId : payload.modelId;
    const QString modelVer = payload.modelVersion.isEmpty() ? cfg_.modelVersion : payload.modelVersion;

    if (cfg_.payloadFormat == QLatin1String("form")) {
        if (contentTypeOut) *contentTypeOut = QStringLiteral("application/x-www-form-urlencoded");
        QUrlQuery query;
        query.addQueryItem(QStringLiteral("request_id"), reqId);
        query.addQueryItem(QStringLiteral("machine_id"), machineId);
        query.addQueryItem(QStringLiteral("product_id"), payload.productId);
        query.addQueryItem(QStringLiteral("frame_id"), QString::number(payload.frameId));
        query.addQueryItem(QStringLiteral("model_id"), modelId);
        query.addQueryItem(QStringLiteral("model_version"), modelVer);
        query.addQueryItem(QStringLiteral("status"), payload.status);
        query.addQueryItem(QStringLiteral("processing_ms"), QString::number(payload.processingMs));
        query.addQueryItem(QStringLiteral("error_code"), payload.errorCode);
        query.addQueryItem(QStringLiteral("serial"), payload.serial);
        query.addQueryItem(QStringLiteral("fcc_id"), payload.fccId);
        query.addQueryItem(QStringLiteral("programId"), cfg_.programId);
        query.addQueryItem(QStringLiteral("password"), pwd);
        query.addQueryItem(QStringLiteral("tsp"), cfg_.tsp);
        query.addQueryItem(QStringLiteral("timestamp"), timestamp);
        return query.toString(QUrl::FullyEncoded).toUtf8();
    }

    if (cfg_.payloadFormat == QLatin1String("xml")) {
        if (contentTypeOut) *contentTypeOut = QStringLiteral("application/xml; charset=utf-8");
        QByteArray xml;
        QXmlStreamWriter w(&xml);
        w.writeStartDocument();
        w.writeStartElement(QStringLiteral("MesRequest"));
        w.writeTextElement(QStringLiteral("RequestId"), reqId);
        w.writeTextElement(QStringLiteral("MachineId"), machineId);
        w.writeTextElement(QStringLiteral("ProductId"), payload.productId);
        w.writeTextElement(QStringLiteral("FrameId"), QString::number(payload.frameId));
        w.writeTextElement(QStringLiteral("ModelId"), modelId);
        w.writeTextElement(QStringLiteral("ModelVersion"), modelVer);
        w.writeTextElement(QStringLiteral("Status"), payload.status);
        w.writeTextElement(QStringLiteral("ProcessingMs"), QString::number(payload.processingMs));
        w.writeTextElement(QStringLiteral("ErrorCode"), payload.errorCode);
        w.writeTextElement(QStringLiteral("Serial"), payload.serial);
        w.writeTextElement(QStringLiteral("FccId"), payload.fccId);
        w.writeTextElement(QStringLiteral("ProgramId"), cfg_.programId);
        w.writeTextElement(QStringLiteral("Password"), pwd);
        w.writeTextElement(QStringLiteral("TSP"), cfg_.tsp);
        w.writeTextElement(QStringLiteral("Timestamp"), timestamp);
        w.writeStartElement(QStringLiteral("Defects"));
        for (const MesDefect& d : payload.defects) {
            w.writeStartElement(QStringLiteral("Defect"));
            w.writeTextElement(QStringLiteral("Class"), d.defectClass);
            w.writeTextElement(QStringLiteral("Confidence"), QString::number(d.confidence, 'f', 4));
            w.writeTextElement(QStringLiteral("BBox"),
                QStringLiteral("%1,%2,%3,%4")
                .arg(d.bbox.x()).arg(d.bbox.y())
                .arg(d.bbox.width()).arg(d.bbox.height()));
            w.writeEndElement();
        }
        w.writeEndElement();
        w.writeEndElement();
        w.writeEndDocument();
        return xml;
    }

    // Default: structured JSON
    if (contentTypeOut) *contentTypeOut = QStringLiteral("application/json; charset=utf-8");
    QJsonObject obj;
    obj.insert(QStringLiteral("request_id"), reqId);
    obj.insert(QStringLiteral("machine_id"), machineId);
    obj.insert(QStringLiteral("product_id"), payload.productId);
    obj.insert(QStringLiteral("frame_id"), static_cast<qint64>(payload.frameId));
    obj.insert(QStringLiteral("model_id"), modelId);
    obj.insert(QStringLiteral("model_version"), modelVer);
    obj.insert(QStringLiteral("status"), payload.status);
    obj.insert(QStringLiteral("processing_ms"), payload.processingMs);
    obj.insert(QStringLiteral("error_code"), payload.errorCode);
    obj.insert(QStringLiteral("serial"), payload.serial);
    obj.insert(QStringLiteral("fcc_id"), payload.fccId);
    obj.insert(QStringLiteral("programId"), cfg_.programId);
    obj.insert(QStringLiteral("password"), pwd);
    obj.insert(QStringLiteral("tsp"), cfg_.tsp);
    obj.insert(QStringLiteral("timestamp"), timestamp);
    obj.insert(QStringLiteral("test"), payload.isTest);

    QJsonArray defectArr;
    for (const MesDefect& d : payload.defects) {
        QJsonObject dObj;
        dObj.insert(QStringLiteral("class"), d.defectClass);
        dObj.insert(QStringLiteral("confidence"), d.confidence);
        QJsonArray bbox;
        bbox.append(d.bbox.x());
        bbox.append(d.bbox.y());
        bbox.append(d.bbox.width());
        bbox.append(d.bbox.height());
        dObj.insert(QStringLiteral("bbox"), bbox);
        defectArr.append(dObj);
    }
    obj.insert(QStringLiteral("defects"), defectArr);

    return QJsonDocument(obj).toJson(QJsonDocument::Compact);
}

void MesClient::sendInspection(const MesPayload& input) {
    MesPayload payload = input;
    if (payload.requestId.trimmed().isEmpty()) {
        payload.requestId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    if (payload.machineId.trimmed().isEmpty()) {
        payload.machineId = cfg_.device;
    }
    if (payload.modelId.trimmed().isEmpty()) {
        payload.modelId = cfg_.modelId;
    }
    if (payload.modelVersion.trimmed().isEmpty()) {
        payload.modelVersion = cfg_.modelVersion;
    }

    QString contentType;
    const QByteArray body = buildBody(payload, /*maskSecrets=*/false, &contentType);
    const QString preview = QString::fromUtf8(buildBody(payload, /*maskSecrets=*/true, nullptr));
    const QUrl targetUrl(cfg_.url);

    executeRequest(QStringLiteral("POST"), targetUrl, body, contentType, payload, preview, /*isQuery=*/false);
}

void MesClient::queryInspection(const QString& serialOrRequestId, bool byRequestId) {
    const QString key = serialOrRequestId.trimmed();
    const QString base = cfg_.queryUrl.isEmpty() ? cfg_.url : cfg_.queryUrl;
    QUrl targetUrl(base);
    QUrlQuery q(targetUrl);
    if (byRequestId) {
        q.addQueryItem(QStringLiteral("request_id"), key);
    }
    else {
        q.addQueryItem(QStringLiteral("serial"), key);
    }
    targetUrl.setQuery(q);

    MesPayload payload;
    if (byRequestId) payload.requestId = key;
    else payload.serial = key;
    payload.isTest = true;

    const QString preview = QStringLiteral("GET %1").arg(targetUrl.toString(QUrl::FullyEncoded));
    executeRequest(QStringLiteral("GET"), targetUrl, QByteArray(), QString(), payload, preview, /*isQuery=*/true);
}

void MesClient::executeRequest(const QString& verb,
    const QUrl& targetUrl,
    const QByteArray& body,
    const QString& contentType,
    const MesPayload& payload,
    const QString& preview,
    bool isQuery) {
    if (!isValidHttpUrl(targetUrl)) {
        MesResult res;
        res.ok = false;
        res.httpOk = false;
        res.networkError = true;
        res.isQuery = isQuery;
        res.isTest = payload.isTest;
        res.serial = payload.serial;
        res.requestId = payload.requestId;
        res.status = QStringLiteral("ERROR");
        res.errorCode = QStringLiteral("INVALID_URL");
        res.message = QStringLiteral("Invalid MES URL: %1").arg(targetUrl.toString());
        res.requestPreview = preview;
        if (isQuery) emit queryFinished(res);
        else emit sendFinished(res);
        return;
    }

    emit sendingStarted(payload.serial.isEmpty() ? payload.requestId : payload.serial,
        preview, payload.isTest, isQuery);

    QNetworkRequest req(targetUrl);
    if (!contentType.isEmpty()) {
        req.setHeader(QNetworkRequest::ContentTypeHeader, contentType);
    }
    req.setRawHeader("Accept", "application/json, application/xml, text/plain, */*");

    auto* elapsed = new QElapsedTimer();
    elapsed->start();

    QNetworkReply* reply = (verb == QLatin1String("GET"))
        ? nam_->get(req)
        : nam_->post(req, body);

#ifndef QT_NO_SSL
    connect(reply, &QNetworkReply::sslErrors, this, [this, reply](const QList<QSslError>& errors) {
        QStringList msgs;
        for (const auto& e : errors) msgs << e.errorString();
        AppLogger::instance().warn(QStringLiteral("[MES] SSL error: %1").arg(msgs.join(QStringLiteral("; "))));
        if (cfg_.ignoreSslErrors) {
            reply->ignoreSslErrors();
        }
        });
#endif

    auto* timeoutTimer = new QTimer(reply);
    timeoutTimer->setSingleShot(true);
    connect(timeoutTimer, &QTimer::timeout, reply, [reply]() {
        reply->setProperty("mesTimedOut", true);
        reply->abort();
        });
    timeoutTimer->start(cfg_.timeoutMs);

    connect(reply, &QNetworkReply::finished, this,
        [this, reply, timeoutTimer, elapsed, payload, preview, isQuery]() {
            timeoutTimer->stop();
            const qint64 ms = elapsed->elapsed();
            delete elapsed;

            const bool timedOut = reply->property("mesTimedOut").toBool();
            const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const bool isNetErr = (reply->error() != QNetworkReply::NoError);
            const QString netErrStr = reply->errorString();
            const QByteArray raw = reply->readAll();
            reply->deleteLater();

            const MesResult res = parseResponse(
                httpStatus, raw, isNetErr, timedOut, netErrStr, ms, payload, preview, isQuery);
            if (isQuery) emit queryFinished(res);
            else emit sendFinished(res);
        });
}

MesResult MesClient::parseResponse(int httpStatus,
    const QByteArray& rawBody,
    bool isNetworkError,
    bool timedOut,
    const QString& netErrorString,
    qint64 latencyMs,
    const MesPayload& payload,
    const QString& requestPreview,
    bool isQuery) const {
    MesResult r;
    r.httpStatus = httpStatus;
    r.httpOk = (!isNetworkError && httpStatus >= 200 && httpStatus < 300);
    r.latencyMs = latencyMs;
    r.isQuery = isQuery;
    r.isTest = payload.isTest;
    r.serial = payload.serial;
    r.fccId = payload.fccId;
    r.requestId = payload.requestId;
    r.machineId = payload.machineId;
    r.productId = payload.productId;
    r.frameId = payload.frameId;
    r.modelId = payload.modelId;
    r.modelVersion = payload.modelVersion;
    r.rawResponse = QString::fromUtf8(rawBody).trimmed();
    r.requestPreview = requestPreview;

    if (timedOut) {
        r.ok = false;
        r.httpOk = false;
        r.networkError = true;
        r.timedOut = true;
        r.status = QStringLiteral("ERROR");
        r.errorCode = QStringLiteral("TIMEOUT");
        r.message = QStringLiteral("Request timeout (%1 ms)").arg(cfg_.timeoutMs);
        return r;
    }

    if (isNetworkError && httpStatus == 0) {
        r.ok = false;
        r.httpOk = false;
        r.networkError = true;
        r.status = QStringLiteral("ERROR");
        r.errorCode = QStringLiteral("NETWORK_ERROR");
        r.message = netErrorString.isEmpty() ? QStringLiteral("Network connection error") : netErrorString;
        return r;
    }

    const QString text = r.rawResponse;
    if (httpStatus >= 400 && text.isEmpty()) {
        r.ok = false;
        r.httpOk = false;
        r.networkError = true;
        r.status = QStringLiteral("ERROR");
        r.errorCode = QStringLiteral("HTTP_%1").arg(httpStatus);
        r.message = QStringLiteral("HTTP %1: %2").arg(httpStatus).arg(netErrorString);
        return r;
    }

    // 1) Structured JSON response
    if (text.startsWith(QLatin1Char('{'))) {
        const QJsonDocument doc = QJsonDocument::fromJson(rawBody);
        if (doc.isObject()) {
            const QJsonObject o = doc.object();
            if (o.contains(QStringLiteral("request_id")))    r.requestId = o.value(QStringLiteral("request_id")).toString();
            if (o.contains(QStringLiteral("machine_id")))    r.machineId = o.value(QStringLiteral("machine_id")).toString();
            if (o.contains(QStringLiteral("product_id")))    r.productId = o.value(QStringLiteral("product_id")).toString();
            if (o.contains(QStringLiteral("frame_id")))      r.frameId = static_cast<quint64>(o.value(QStringLiteral("frame_id")).toVariant().toULongLong());
            if (o.contains(QStringLiteral("model_id")))      r.modelId = o.value(QStringLiteral("model_id")).toString();
            if (o.contains(QStringLiteral("model_version"))) r.modelVersion = o.value(QStringLiteral("model_version")).toString();
            if (o.contains(QStringLiteral("processing_ms"))) r.processingMs = o.value(QStringLiteral("processing_ms")).toInt(0);
            if (o.contains(QStringLiteral("error_code")))    r.errorCode = o.value(QStringLiteral("error_code")).toString().trimmed();
            if (o.contains(QStringLiteral("serial")))        r.serial = o.value(QStringLiteral("serial")).toString();
            if (o.contains(QStringLiteral("fcc_id")))        r.fccId = o.value(QStringLiteral("fcc_id")).toString();

            const QJsonArray defectArr = o.value(QStringLiteral("defects")).toArray();
            for (const QJsonValue& val : defectArr) {
                if (!val.isObject()) continue;
                const QJsonObject dObj = val.toObject();
                MesDefect d;
                d.defectClass = dObj.value(QStringLiteral("class")).toString();
                d.confidence = dObj.value(QStringLiteral("confidence")).toDouble(0.0);
                const QJsonValue bboxVal = dObj.value(QStringLiteral("bbox"));
                if (bboxVal.isArray()) {
                    const QJsonArray b = bboxVal.toArray();
                    if (b.size() >= 4) {
                        d.bbox = QRect(b.at(0).toInt(), b.at(1).toInt(), b.at(2).toInt(), b.at(3).toInt());
                    }
                }
                else if (bboxVal.isObject()) {
                    const QJsonObject b = bboxVal.toObject();
                    const int w = b.contains(QStringLiteral("w")) ? b.value(QStringLiteral("w")).toInt()
                        : b.value(QStringLiteral("width")).toInt();
                    const int h = b.contains(QStringLiteral("h")) ? b.value(QStringLiteral("h")).toInt()
                        : b.value(QStringLiteral("height")).toInt();
                    d.bbox = QRect(b.value(QStringLiteral("x")).toInt(),
                        b.value(QStringLiteral("y")).toInt(), w, h);
                }
                r.defects.push_back(d);
            }

            const QString msg = o.value(QStringLiteral("message")).toString(
                o.value(QStringLiteral("msg")).toString(
                    o.value(QStringLiteral("error")).toString()));

            const QString rawStatus = o.value(QStringLiteral("status")).toString().trimmed().toUpper();
            if (rawStatus == QLatin1String("OK") || rawStatus == QLatin1String("1") || rawStatus == QLatin1String("PASS")) {
                r.status = QStringLiteral("OK");
                // HTTP 2xx does not imply OK if error_code is present!
                r.ok = r.httpOk && isZeroOrEmptyErrorCode(r.errorCode);
            }
            else if (rawStatus == QLatin1String("NG")) {
                r.status = QStringLiteral("NG");
                r.ok = false;
            }
            else if (rawStatus == QLatin1String("ERROR") || rawStatus == QLatin1String("FAIL") || rawStatus == QLatin1String("0")) {
                r.status = QStringLiteral("ERROR");
                r.ok = false;
            }
            else if (o.contains(QStringLiteral("ok")) || o.contains(QStringLiteral("success")) || o.contains(QStringLiteral("code"))) {
                const bool boolOk = o.contains(QStringLiteral("ok"))
                    ? o.value(QStringLiteral("ok")).toBool(false)
                    : o.value(QStringLiteral("success")).toBool(false);
                const QString code = o.value(QStringLiteral("code")).toVariant().toString();
                const bool codeOk = (code == QLatin1String("1") || code.compare(QLatin1String("OK"), Qt::CaseInsensitive) == 0);
                r.ok = r.httpOk && (boolOk || codeOk) && isZeroOrEmptyErrorCode(r.errorCode);
                r.status = r.ok ? QStringLiteral("OK") : QStringLiteral("ERROR");
            }
            else {
                r.status = QStringLiteral("ERROR");
                r.ok = false;
            }

            r.message = !msg.isEmpty() ? msg
                : (!r.errorCode.isEmpty() ? r.errorCode : r.status);
            return r;
        }
    }

    // 2) XML response. Parsed token by token: readElementText() must not be
    // called on container elements such as <MesResponse>, because it aborts
    // with UnexpectedElementError when the element has child elements and the
    // whole payload would be dropped.
    if (text.startsWith(QLatin1Char('<'))) {
        QXmlStreamReader xr(rawBody);
        QStringList path;
        QString leafText;
        bool inDefect = false;
        MesDefect currentDefect;
        QString msg;
        while (!xr.atEnd()) {
            const auto token = xr.readNext();
            if (token == QXmlStreamReader::StartElement) {
                const QString name = xr.name().toString().toLower();
                path.append(name);
                leafText.clear();
                if (name == QLatin1String("defect")) {
                    inDefect = true;
                    currentDefect = MesDefect{};
                }
            }
            else if (token == QXmlStreamReader::Characters) {
                if (!xr.isWhitespace()) leafText += xr.text().toString();
            }
            else if (token == QXmlStreamReader::EndElement) {
                const QString name = path.isEmpty() ? QString() : path.takeLast();
                const QString val = leafText.trimmed();
                leafText.clear();
                if (name == QLatin1String("defect")) {
                    if (inDefect) {
                        inDefect = false;
                        r.defects.push_back(currentDefect);
                    }
                }
                else if (inDefect) {
                    if (name == QLatin1String("class")) currentDefect.defectClass = val;
                    else if (name == QLatin1String("confidence")) currentDefect.confidence = val.toDouble();
                    else if (name == QLatin1String("bbox")) {
                        const QStringList parts = val.split(QLatin1Char(','));
                        if (parts.size() >= 4) {
                            currentDefect.bbox = QRect(parts[0].toInt(), parts[1].toInt(),
                                parts[2].toInt(), parts[3].toInt());
                        }
                    }
                }
                else if (name == QLatin1String("request_id") || name == QLatin1String("requestid")) r.requestId = val;
                else if (name == QLatin1String("machine_id") || name == QLatin1String("machineid")) r.machineId = val;
                else if (name == QLatin1String("product_id") || name == QLatin1String("productid")) r.productId = val;
                else if (name == QLatin1String("frame_id") || name == QLatin1String("frameid")) r.frameId = val.toULongLong();
                else if (name == QLatin1String("model_id") || name == QLatin1String("modelid")) r.modelId = val;
                else if (name == QLatin1String("model_version") || name == QLatin1String("modelversion")) r.modelVersion = val;
                else if (name == QLatin1String("processing_ms") || name == QLatin1String("processingms")) r.processingMs = val.toInt();
                else if (name == QLatin1String("error_code") || name == QLatin1String("errorcode")) r.errorCode = val;
                else if (name == QLatin1String("serial")) r.serial = val;
                else if (name == QLatin1String("status") || name == QLatin1String("result") || name == QLatin1String("code")) r.status = val.toUpper();
                else if (name == QLatin1String("message") || name == QLatin1String("msg") || name == QLatin1String("error")) msg = val;
            }
        }
        if (r.status == QLatin1String("1") || r.status == QLatin1String("OK") || r.status == QLatin1String("PASS")) {
            r.status = QStringLiteral("OK");
            r.ok = r.httpOk && isZeroOrEmptyErrorCode(r.errorCode);
        }
        else if (r.status == QLatin1String("NG")) {
            r.ok = false;
        }
        else {
            r.status = QStringLiteral("ERROR");
            r.ok = false;
        }
        r.message = !msg.isEmpty() ? msg : (!r.errorCode.isEmpty() ? r.errorCode : r.status);
        return r;
    }

    // 3) Plain SFIS text format: "1 OK", "0 Sai ma tram", "0 Chua qua tram truoc"
    if (text == QLatin1String("1") || text.startsWith(QStringLiteral("1 ")) ||
        text.compare(QLatin1String("OK"), Qt::CaseInsensitive) == 0 ||
        text.compare(QLatin1String("PASS"), Qt::CaseInsensitive) == 0) {
        r.status = QStringLiteral("OK");
        r.ok = r.httpOk;
        const QString tail = text.startsWith(QStringLiteral("1 ")) ? text.mid(2).trimmed() : text;
        r.message = tail.isEmpty() ? QStringLiteral("OK") : tail;
        return r;
    }

    if (text == QLatin1String("0") || text.startsWith(QStringLiteral("0 "))) {
        r.status = QStringLiteral("ERROR");
        r.ok = false;
        const QString tail = text.mid(1).trimmed();
        r.errorCode = tail.isEmpty() ? QStringLiteral("MES_REJECTED") : tail;
        r.message = tail.isEmpty() ? QStringLiteral("Rejected by MES") : tail;
        return r;
    }

    r.status = QStringLiteral("ERROR");
    r.ok = false;
    r.errorCode = QStringLiteral("UNRECOGNIZED_RESPONSE");
    r.message = text.isEmpty() ? QStringLiteral("Empty response (HTTP %1)").arg(httpStatus) : text;
    return r;
}