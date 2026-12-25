#pragma once

#include <QObject>
#include <QRect>
#include <QString>
#include <QVector>

class QNetworkAccessManager;

struct MesDefect {
    QString defectClass;
    double confidence = 0.0;
    QRect bbox; // x, y, width, height
};

struct MesConfig {
    // Disabled until a mes_config.json with "enabled": true is loaded: a missing
    // or invalid config must never send requests to the default URL.
    bool enabled = false;
    bool sendOnPassOnly = true;
    bool failOnMesReject = true;
    bool ignoreSslErrors = false;
    QString url = QStringLiteral("http://127.0.0.1:5000/api/mes/check");
    QString queryUrl; // optional override; defaults to url if empty
    QString payloadFormat = QStringLiteral("json"); // "json" | "form" | "xml"
    int timeoutMs = 5000;
    QString programId;
    QString device;     // maps to machine_id
    QString tsp;
    QString modelId = QStringLiteral("aoi_ocr_logo");
    QString modelVersion = QStringLiteral("1.0.0");
    QString password;
    QString configPath;

    bool isValid() const { return !url.trimmed().isEmpty(); }
};

struct MesPayload {
    QString requestId;
    QString machineId;
    QString productId;
    QString serial;
    QString fccId;
    quint64 frameId = 0;
    QString modelId;
    QString modelVersion;
    QString status = QStringLiteral("OK"); // "OK" | "NG" | "ERROR"
    QVector<MesDefect> defects;
    int processingMs = 0;
    QString errorCode;
    bool isTest = false;
};

struct MesResult {
    bool ok = false;       // true ONLY when httpOk && status == "OK" && no errorCode
    bool httpOk = false;   // HTTP 2xx transport success (does NOT imply status == OK)
    bool networkError = false;
    bool timedOut = false;
    bool isQuery = false;
    bool isTest = false;
    int httpStatus = 0;
    qint64 latencyMs = 0;

    // Structured response schema
    QString requestId;
    QString machineId;
    QString productId;
    quint64 frameId = 0;
    QString modelId;
    QString modelVersion;
    QString status;        // "OK" | "NG" | "ERROR"
    QVector<MesDefect> defects;
    int processingMs = 0;
    QString errorCode;

    // Context & debug strings
    QString serial;
    QString fccId;
    QString message;
    QString rawResponse;
    QString requestPreview;
};

class MesClient : public QObject {
    Q_OBJECT

public:
    explicit MesClient(QObject* parent = nullptr);

    bool loadConfig(const QString& path, QString* errorOut = nullptr);
    void setConfig(const MesConfig& cfg) { cfg_ = cfg; }
    const MesConfig& config() const { return cfg_; }

    void sendInspection(const MesPayload& payload);
    void queryInspection(const QString& serialOrRequestId, bool byRequestId = false);

signals:
    void configLoaded(const MesConfig& cfg);
    void sendingStarted(const QString& serial, const QString& requestPreview, bool isTest, bool isQuery);
    void sendFinished(const MesResult& result);
    void queryFinished(const MesResult& result);

private:
    QByteArray buildBody(const MesPayload& payload, bool maskSecrets, QString* contentTypeOut) const;
    void executeRequest(const QString& verb,
        const QUrl& url,
        const QByteArray& body,
        const QString& contentType,
        const MesPayload& payload,
        const QString& preview,
        bool isQuery);
    MesResult parseResponse(int httpStatus,
        const QByteArray& rawBody,
        bool isNetworkError,
        bool timedOut,
        const QString& netErrorString,
        qint64 latencyMs,
        const MesPayload& payload,
        const QString& requestPreview,
        bool isQuery) const;

    QNetworkAccessManager* nam_ = nullptr;
    MesConfig cfg_;
};