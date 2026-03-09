#pragma once

#include <QString>
#include <QStringList>

class QJsonObject;

class DaemonClientQt {
 public:
  explicit DaemonClientQt(QString host = QStringLiteral("127.0.0.1"), int port = 4721);

  void setEndpoint(const QString& host, int port);
  [[nodiscard]] QString host() const;
  [[nodiscard]] int port() const;

  [[nodiscard]] bool send(const QStringList& tokens, QJsonObject* result, QString* error_message) const;

 private:
  QString host_;
  int port_{4721};
};
