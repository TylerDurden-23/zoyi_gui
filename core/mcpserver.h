#pragma once

#include <QByteArray>
#include <QElapsedTimer>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <functional>
#include <memory>

#include "core/measure.h"

class QTcpServer;
class QTcpSocket;
class QTimer;
class ScpiClient;

// What the MCP server needs from the window: link and mode state, the mode switch, the
// scope readouts. Implemented by MainWindow.
class McpHost {
public:
    virtual ~McpHost() = default;
    struct Status {
        bool online = false;
        QString port, idn;
        QString mode; // SCOP, DMM, GEN or empty
        bool parallel = false; // SYST:PAR ON: one session for every mode
        bool reconnect = false; // auto reconnect on (a mode switch without SYST:PAR needs it)
    };
    virtual Status mcpStatus() const = 0;
    // SCOP, DMM or GEN; false with a reason when it cannot start.
    virtual bool mcpSwitchMode(const QString &mode, QString *why) = 0;
    // The readouts the bottom bar shows for channel 0/1; false with a reason when there are none.
    virtual bool mcpMeasurements(int ch, meas::Result &out, QString *why) const = 0;
};

// Model Context Protocol server (Streamable HTTP transport, JSON responses only) on
// 127.0.0.1 and ::1. Tools go through the app's own SCPI queue (UI lane), so they share
// the link with the window. Off until start().
class McpServer : public QObject {
    Q_OBJECT
public:
    McpServer(McpHost *host, ScpiClient *client, QObject *parent = nullptr);
    ~McpServer() override;
    bool start(quint16 port, QString *why);
    void stop();
    bool running() const;
    quint16 port() const { return m_port; }
    QString url() const;

signals:
    void log(const QString &line); // console lines ("." / "!" / "->" / "<-")

public slots:
    void onResponse(qint64 cookie, const QString &cmd, const QString &answer);
    void onRawResponse(qint64 cookie, const QString &cmd, const QByteArray &data);
    void onLinkDown();

private:
    using Done = std::function<void(const QJsonValue &response)>; // a JSON-RPC response, or undefined
    using Result = std::function<void(const QJsonObject &result)>; // a tools/call result
    using Reply = std::function<void(bool ok, const QString &text, const QByteArray &raw)>;
    struct Conn {
        QByteArray buffer;
        bool busy = false;       // a request is being answered: the next one waits
        bool closeAfter = false; // HTTP/1.0 or Connection: close
    };
    struct Pending {
        Reply reply;
        QTimer *timer = nullptr;
        qint64 partner = 0; // the SYST:ERR? sent behind this command
    };
    struct Log { // dmm_log
        QJsonArray rows;
        QElapsedTimer clock;
        qint64 lastSeq = -1, durationMs = 0;
        int intervalMs = 500;
        quint32 gen = 0;
    };

    void onConnection();
    void onReadable(QTcpSocket *socket);
    void processBuffer(QTcpSocket *socket);
    void respond(QTcpSocket *socket, int status, const QByteArray &body,
                 const QByteArray &type = "application/json", const QList<QByteArray> &extra = {});
    void handleBody(QTcpSocket *socket, const QByteArray &body);
    void handleMessage(const QJsonObject &message, const Done &done);
    QJsonObject toolList() const;
    void callTool(const QString &name, const QJsonObject &args, const Result &result);

    // One SCPI exchange through the client's UI lane: a query (wantsReply) or a set, plus a
    // SYST:ERR? right behind it when errReply is given. quiet: no echo by the client (logged here).
    void scpi(const QString &cmd, bool wantsReply, bool raw, bool quiet, int timeoutMs, const Reply &reply,
              const Reply &errReply = Reply());
    void track(qint64 cookie, const QString &cmd, int timeoutMs, const QString &key, qint64 partner,
               const Reply &reply);
    void fail(qint64 cookie, const QString &why);
    // A set, then SYST:ERR?: the reply text is the error ("0,..." when none).
    void scpiSet(const QString &cmd, const Reply &reply);
    void dmmRead(const std::function<void(bool ok, const QJsonObject &reading, const QString &why)> &done);
    void dmmLog(const std::shared_ptr<Log> &log, const Result &result);
    void waitMode(const QString &want, int triesLeft, quint32 gen, const Result &result);
    void waitDmmReading(int triesLeft, quint32 gen, const Result &result);
    bool dmmReachable(QString *why) const;

    McpHost *m_host;
    QPointer<ScpiClient> m_client;
    QList<QTcpServer *> m_servers;
    QHash<QTcpSocket *, Conn> m_conns;
    QHash<qint64, Pending> m_pending;
    quint32 m_next = 0;
    quint32 m_gen = 0; // bumped by stop()
    quint16 m_port = 0;
    QByteArray m_session;
};
