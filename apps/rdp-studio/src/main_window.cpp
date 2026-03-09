#include "main_window.hpp"

#include <QDir>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QImage>
#include <QKeyEvent>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPixmap>
#include <QPushButton>
#include <QSpinBox>
#include <QTextEdit>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

#include "daemon_client_qt.hpp"
#include "preview_widget.hpp"

namespace {

QString SessionStateText(int state_value) {
  switch (state_value) {
    case 0:
      return QStringLiteral("空闲");
    case 1:
      return QStringLiteral("连接中");
    case 2:
      return QStringLiteral("已连接");
    case 3:
      return QStringLiteral("录屏中");
    case 4:
      return QStringLiteral("已关闭");
    default:
      return QStringLiteral("未知");
  }
}

}  // namespace

MainWindow::MainWindow()
    : daemon_host_input_(nullptr),
      daemon_port_input_(nullptr),
      host_input_(nullptr),
      port_input_(nullptr),
      user_input_(nullptr),
      connect_button_(nullptr),
      preview_label_(nullptr),
      connection_state_label_(nullptr),
      session_state_label_(nullptr),
      event_log_(nullptr),
      screenshot_button_(nullptr),
      start_record_button_(nullptr),
      stop_record_button_(nullptr),
      poll_timer_(new QTimer(this)),
      daemon_client_(new DaemonClientQt()) {
  setWindowTitle(QStringLiteral("RDP Studio"));
  resize(1200, 760);
  setCentralWidget(CreateCentralWidget());

  connect(connect_button_, &QPushButton::clicked, this, [this]() { HandleConnectClicked(); });
  connect(screenshot_button_, &QPushButton::clicked, this, [this]() { HandleScreenshotClicked(); });
  connect(start_record_button_, &QPushButton::clicked, this, [this]() { HandleRecordStartClicked(); });
  connect(stop_record_button_, &QPushButton::clicked, this, [this]() { HandleRecordStopClicked(); });
  connect(poll_timer_, &QTimer::timeout, this, [this]() { PollSessionInfo(); });

  preview_label_->setKeyCallback([this](quint32 scan_code, bool pressed) { HandlePreviewKey(scan_code, pressed); });
  preview_label_->setMouseButtonCallback(
      [this](const QPoint& remote_point, Qt::MouseButton button, bool pressed) {
        HandlePreviewMouseButton(remote_point, button, pressed);
      });
  preview_label_->setMouseMoveCallback(
      [this](const QPoint& remote_point, Qt::MouseButtons buttons) { HandlePreviewMouseMove(remote_point, buttons); });

  poll_timer_->setInterval(1000);
  UpdateButtonStates();
}

MainWindow::~MainWindow() {
  delete daemon_client_;
}

QWidget* MainWindow::CreateCentralWidget() {
  auto* central = new QWidget(this);
  auto* root_layout = new QGridLayout(central);

  root_layout->addWidget(CreateConnectionPanel(), 0, 0);
  root_layout->addWidget(CreateStatusPanel(), 1, 0);
  root_layout->addWidget(CreateControlsPanel(), 2, 0);
  root_layout->addWidget(CreatePreviewPanel(), 0, 1, 3, 1);
  root_layout->setColumnStretch(0, 0);
  root_layout->setColumnStretch(1, 1);
  root_layout->setRowStretch(2, 1);

  return central;
}

QWidget* MainWindow::CreateConnectionPanel() {
  auto* group = new QGroupBox(QStringLiteral("连接区"), this);
  auto* layout = new QGridLayout(group);

  daemon_host_input_ = new QLineEdit(group);
  daemon_host_input_->setText(QStringLiteral("127.0.0.1"));

  daemon_port_input_ = new QSpinBox(group);
  daemon_port_input_->setRange(1, 65535);
  daemon_port_input_->setValue(4721);

  host_input_ = new QLineEdit(group);
  host_input_->setPlaceholderText(QStringLiteral("目标主机或 IP"));

  port_input_ = new QSpinBox(group);
  port_input_->setRange(1, 65535);
  port_input_->setValue(3389);

  user_input_ = new QLineEdit(group);
  user_input_->setPlaceholderText(QStringLiteral("用户名"));

  connect_button_ = new QPushButton(QStringLiteral("打开会话"), group);

  layout->addWidget(new QLabel(QStringLiteral("守护进程主机"), group), 0, 0);
  layout->addWidget(daemon_host_input_, 0, 1);
  layout->addWidget(new QLabel(QStringLiteral("守护进程端口"), group), 1, 0);
  layout->addWidget(daemon_port_input_, 1, 1);
  layout->addWidget(new QLabel(QStringLiteral("远程主机"), group), 2, 0);
  layout->addWidget(host_input_, 2, 1);
  layout->addWidget(new QLabel(QStringLiteral("远程端口"), group), 3, 0);
  layout->addWidget(port_input_, 3, 1);
  layout->addWidget(new QLabel(QStringLiteral("用户名"), group), 4, 0);
  layout->addWidget(user_input_, 4, 1);
  layout->addWidget(connect_button_, 5, 0, 1, 2);

  return group;
}

QWidget* MainWindow::CreatePreviewPanel() {
  auto* group = new QGroupBox(QStringLiteral("预览区"), this);
  auto* layout = new QVBoxLayout(group);

  preview_label_ = new PreviewWidget(group);
  preview_label_->setText(QStringLiteral("远程桌面预览将在此显示"));
  preview_label_->setMinimumSize(800, 540);
  preview_label_->setAlignment(Qt::AlignCenter);
  preview_label_->setStyleSheet(
      QStringLiteral("background:#10151c;color:#d8dee9;border:1px solid #3b4252;"));

  layout->addWidget(preview_label_);
  return group;
}

QWidget* MainWindow::CreateStatusPanel() {
  auto* group = new QGroupBox(QStringLiteral("状态区"), this);
  auto* layout = new QVBoxLayout(group);

  connection_state_label_ = new QLabel(QStringLiteral("连接状态：未连接"), group);
  session_state_label_ = new QLabel(QStringLiteral("会话状态：空闲"), group);
  event_log_ = new QTextEdit(group);
  event_log_->setReadOnly(true);
  event_log_->setPlainText(QStringLiteral("等待会话事件..."));

  layout->addWidget(connection_state_label_);
  layout->addWidget(session_state_label_);
  layout->addWidget(event_log_);
  return group;
}

QWidget* MainWindow::CreateControlsPanel() {
  auto* group = new QGroupBox(QStringLiteral("控制区"), this);
  auto* layout = new QVBoxLayout(group);
  auto* button_row = new QHBoxLayout();

  screenshot_button_ = new QPushButton(QStringLiteral("截图并预览"), group);
  start_record_button_ = new QPushButton(QStringLiteral("开始录屏"), group);
  stop_record_button_ = new QPushButton(QStringLiteral("停止录屏"), group);

  button_row->addWidget(screenshot_button_);
  button_row->addWidget(start_record_button_);
  button_row->addWidget(stop_record_button_);

  layout->addLayout(button_row);
  layout->addWidget(new QLabel(QStringLiteral("下一步将在这里接入键鼠事件转发和持续预览。"), group));
  return group;
}

void MainWindow::AppendLog(const QString& message) {
  event_log_->append(message);
}

void MainWindow::UpdateButtonStates() {
  const bool has_session = !session_id_.isEmpty();
  screenshot_button_->setEnabled(has_session);
  start_record_button_->setEnabled(has_session);
  stop_record_button_->setEnabled(has_session);
}

void MainWindow::UpdateDaemonEndpoint() {
  daemon_client_->setEndpoint(daemon_host_input_->text().trimmed(), daemon_port_input_->value());
}

void MainWindow::HandleConnectClicked() {
  UpdateDaemonEndpoint();

  QJsonObject result;
  QString error_message;
  const bool ok = daemon_client_->send(
      {QStringLiteral("session"), QStringLiteral("open"), QStringLiteral("--host"), host_input_->text().trimmed(),
       QStringLiteral("--user"), user_input_->text().trimmed(), QStringLiteral("--port"),
       QString::number(port_input_->value())},
      &result, &error_message);

  if (!ok) {
    connection_state_label_->setText(QStringLiteral("连接状态：失败"));
    AppendLog(QStringLiteral("打开会话失败：%1").arg(error_message));
    return;
  }

  session_id_ = result.value(QStringLiteral("session_id")).toString();
  connection_state_label_->setText(QStringLiteral("连接状态：已连接到守护进程"));
  session_state_label_->setText(QStringLiteral("会话状态：已创建 %1").arg(session_id_));
  AppendLog(QStringLiteral("会话已打开：%1").arg(session_id_));
  poll_timer_->start();
  UpdateButtonStates();
  HandleScreenshotClicked();
}

void MainWindow::HandleScreenshotClicked() {
  if (session_id_.isEmpty()) {
    return;
  }

  UpdateDaemonEndpoint();
  const QString output_path = QDir::temp().filePath(QStringLiteral("rdp-studio-preview-%1.ppm").arg(session_id_));

  QJsonObject result;
  QString error_message;
  const bool ok = daemon_client_->send(
      {QStringLiteral("capture"), QStringLiteral("--session"), session_id_, QStringLiteral("--output"), output_path},
      &result, &error_message);

  if (!ok) {
    AppendLog(QStringLiteral("截图失败：%1").arg(error_message));
    return;
  }

  const QImage image(output_path);
  if (image.isNull()) {
    AppendLog(QStringLiteral("截图已生成，但加载预览失败：%1").arg(output_path));
    return;
  }

  remote_frame_size_ = image.size();
  preview_label_->setRemoteFrameSize(remote_frame_size_);
  preview_label_->setPixmap(QPixmap::fromImage(image).scaled(preview_label_->size(), Qt::KeepAspectRatio,
                                                             Qt::SmoothTransformation));
  AppendLog(QStringLiteral("截图完成：%1 × %2").arg(result.value(QStringLiteral("width")).toInt()).arg(
      result.value(QStringLiteral("height")).toInt()));
}

void MainWindow::HandleRecordStartClicked() {
  if (session_id_.isEmpty()) {
    return;
  }

  UpdateDaemonEndpoint();
  QJsonObject result;
  QString error_message;
  const QString output_path = QDir::temp().filePath(QStringLiteral("%1.mp4").arg(session_id_));
  const bool ok = daemon_client_->send(
      {QStringLiteral("record"), QStringLiteral("start"), QStringLiteral("--session"), session_id_,
       QStringLiteral("--output"), output_path},
      &result, &error_message);
  if (!ok) {
    AppendLog(QStringLiteral("开始录屏失败：%1").arg(error_message));
    return;
  }
  AppendLog(QStringLiteral("录屏开始：%1").arg(result.value(QStringLiteral("details")).toString()));
}

void MainWindow::HandleRecordStopClicked() {
  if (session_id_.isEmpty()) {
    return;
  }

  UpdateDaemonEndpoint();
  QJsonObject result;
  QString error_message;
  const bool ok = daemon_client_->send(
      {QStringLiteral("record"), QStringLiteral("stop"), QStringLiteral("--session"), session_id_},
      &result, &error_message);
  if (!ok) {
    AppendLog(QStringLiteral("停止录屏失败：%1").arg(error_message));
    return;
  }
  AppendLog(QStringLiteral("录屏已停止"));
}

void MainWindow::PollSessionInfo() {
  if (session_id_.isEmpty()) {
    return;
  }

  UpdateDaemonEndpoint();
  QJsonObject result;
  QString error_message;
  const bool ok = daemon_client_->send(
      {QStringLiteral("session"), QStringLiteral("info"), QStringLiteral("--session"), session_id_}, &result,
      &error_message);

  if (!ok) {
    session_state_label_->setText(QStringLiteral("会话状态：查询失败"));
    AppendLog(QStringLiteral("查询会话失败：%1").arg(error_message));
    poll_timer_->stop();
    return;
  }

  const QString state_text = SessionStateText(result.value(QStringLiteral("state")).toInt());
  const int frame_updates = result.value(QStringLiteral("frame_update_count")).toInt();
  const bool native_backend = result.value(QStringLiteral("uses_native_backend")).toBool();
  remote_frame_size_ = QSize(result.value(QStringLiteral("width")).toInt(), result.value(QStringLiteral("height")).toInt());
  preview_label_->setRemoteFrameSize(remote_frame_size_);
  session_state_label_->setText(
      QStringLiteral("会话状态：%1 | 帧更新：%2 | 后端：%3")
          .arg(state_text)
          .arg(frame_updates)
          .arg(native_backend ? QStringLiteral("真实后端") : QStringLiteral("模拟后端")));
}

void MainWindow::HandlePreviewKey(quint32 scan_code, bool pressed) {
  if (session_id_.isEmpty()) {
    return;
  }

  UpdateDaemonEndpoint();
  QJsonObject result;
  QString error_message;
  const QString action = pressed ? QStringLiteral("down") : QStringLiteral("up");
  if (!daemon_client_->send({QStringLiteral("input"), QStringLiteral("key"), QStringLiteral("--session"), session_id_,
                             QStringLiteral("--code"), QString::number(scan_code), QStringLiteral("--action"), action},
                            &result, &error_message)) {
    AppendLog(QStringLiteral("键盘事件发送失败：%1").arg(error_message));
  }
}

void MainWindow::HandlePreviewMouseButton(const QPoint& remote_point, Qt::MouseButton button, bool pressed) {
  int button_mask = 0;
  if (button == Qt::LeftButton) {
    button_mask = 0x1000;
  } else if (button == Qt::RightButton) {
    button_mask = 0x2000;
  } else if (button == Qt::MiddleButton) {
    button_mask = 0x4000;
  }

  SendMouseCommand(remote_point, button_mask, pressed ? QStringLiteral("down") : QStringLiteral("up"));
}

void MainWindow::HandlePreviewMouseMove(const QPoint& remote_point, Qt::MouseButtons buttons) {
  int button_mask = 0;
  if (buttons.testFlag(Qt::LeftButton)) {
    button_mask |= 0x1000;
  }
  if (buttons.testFlag(Qt::RightButton)) {
    button_mask |= 0x2000;
  }
  if (buttons.testFlag(Qt::MiddleButton)) {
    button_mask |= 0x4000;
  }

  SendMouseCommand(remote_point, button_mask, QStringLiteral("move"));
}

void MainWindow::SendMouseCommand(const QPoint& remote_point, int button_mask, const QString& action) {
  if (session_id_.isEmpty()) {
    return;
  }

  UpdateDaemonEndpoint();
  QJsonObject result;
  QString error_message;
  if (!daemon_client_->send({QStringLiteral("input"), QStringLiteral("mouse"), QStringLiteral("--session"), session_id_,
                             QStringLiteral("--x"), QString::number(remote_point.x()), QStringLiteral("--y"),
                             QString::number(remote_point.y()), QStringLiteral("--button-mask"),
                             QString::number(button_mask), QStringLiteral("--action"), action},
                            &result, &error_message)) {
    AppendLog(QStringLiteral("鼠标事件发送失败：%1").arg(error_message));
  }
}
