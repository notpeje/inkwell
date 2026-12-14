#pragma once

// Faux serveur HTTP local pour les tests de l'IA : garde la dernière requête reçue
// (méthode, chemin, en-têtes, corps) et renvoie la réponse réglée (statut, corps JSON).
// silent : ne répond jamais (test du délai).

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>

class FakeAiServer
{
public:
    struct Request {
        QByteArray method, path, body;
        QHash<QByteArray, QByteArray> headers;   // noms en minuscules
    };

    FakeAiServer()
    {
        m_server.listen(QHostAddress::LocalHost);
        QObject::connect(&m_server, &QTcpServer::newConnection, &m_server, [this] {
            while (QTcpSocket *socket = m_server.nextPendingConnection()) {
                QObject::connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
                QObject::connect(socket, &QTcpSocket::readyRead, socket, [this, socket] { onRead(socket); });
            }
        });
    }

    QString url() const { return QStringLiteral("http://127.0.0.1:%1/v1").arg(m_server.serverPort()); }
    int requestCount() const { return m_count; }
    const Request &last() const { return m_last; }

    int status = 200;
    QByteArray body = R"({"choices":[{"message":{"role":"assistant","content":"ok"}}]})";
    bool silent = false;

private:
    void onRead(QTcpSocket *socket)
    {
        QByteArray &buffer = m_buffers[socket];
        buffer += socket->readAll();
        const qsizetype headerEnd = buffer.indexOf("\r\n\r\n");
        if (headerEnd < 0)
            return;
        Request request;
        const QList<QByteArray> lines = buffer.left(headerEnd).split('\n');
        const QList<QByteArray> first = lines.value(0).trimmed().split(' ');
        request.method = first.value(0);
        request.path = first.value(1);
        for (qsizetype i = 1; i < lines.size(); ++i) {
            const qsizetype colon = lines[i].indexOf(':');
            if (colon > 0)
                request.headers.insert(lines[i].left(colon).trimmed().toLower(), lines[i].mid(colon + 1).trimmed());
        }
        const qsizetype length = request.headers.value("content-length", "0").toLongLong();
        if (buffer.size() - headerEnd - 4 < length)
            return;   // corps incomplet
        request.body = buffer.mid(headerEnd + 4, length);
        m_buffers.remove(socket);
        m_last = request;
        ++m_count;
        if (silent)
            return;
        socket->write("HTTP/1.1 " + QByteArray::number(status) + " X\r\nContent-Type: application/json\r\n"
                      "Content-Length: " + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
        socket->disconnectFromHost();
    }

    QTcpServer m_server;
    QHash<QTcpSocket *, QByteArray> m_buffers;
    Request m_last;
    int m_count = 0;
};
