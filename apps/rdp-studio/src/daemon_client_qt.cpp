#include "daemon_client_qt.hpp"

#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpSocket>

#if defined(_WIN32)
#include <winsock2.h>
#else
#include <sys/socket.h>
#endif

DaemonClientQt::DaemonClientQt(QString host, int port) : host_(std::move(host)), port_(port) {}

void DaemonClientQt::setEndpoint(const QString& host, int port) {
  host_ = host;
  port_ = port;
}

QString DaemonClientQt::host() const {
  return host_;
}

int DaemonClientQt::port() const {
  return port_;
}

bool DaemonClientQt::send(const QStringList& tokens, QJsonObject* result, QString* error_message) const {
  if (result == nullptr || error_message == nullptr) {
    return false;
  }

  QTcpSocket socket;
  socket.connectToHost(host_, static_cast<quint16>(port_));
  if (!socket.waitForConnected(1500)) {
    *error_message = QStringLiteral("连接守护进程失败: %1").arg(socket.errorString());
    return false;
  }

  QByteArray payload;
  for (const QString& token : tokens) {
    payload.append(token.toUtf8());
    payload.push_back('\0');
  }

  if (socket.write(payload) != payload.size() || !socket.waitForBytesWritten(1500)) {
    *error_message = QStringLiteral("发送请求失败: %1").arg(socket.errorString());
    return false;
  }

  if (socket.socketDescriptor() != -1) {
#if defined(_WIN32)
    ::shutdown(static_cast<SOCKET>(socket.socketDescriptor()), SD_SEND);
#else
    ::shutdown(socket.socketDescriptor(), SHUT_WR);
#endif
  }

  if (!socket.waitForReadyRead(1500)) {
    *error_message = QStringLiteral("等待守护进程响应超时");
    return false;
  }

  QByteArray response = socket.readAll();
  while (socket.waitForReadyRead(100)) {
    response += socket.readAll();
  }

  const QJsonDocument document = QJsonDocument::fromJson(response);
  if (!document.isObject()) {
    *error_message = QStringLiteral("守护进程返回了无效 JSON");
    return false;
  }

  *result = document.object();
  if ((*result).value(QStringLiteral("status")).toString() != QStringLiteral("ok")) {
    *error_message = (*result).value(QStringLiteral("message")).toString(QStringLiteral("未知错误"));
    return false;
  }

  return true;
}
