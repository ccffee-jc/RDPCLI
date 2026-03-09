#pragma once

#include <QMainWindow>

class DaemonClientQt;
class QLabel;
class QLineEdit;
class QPoint;
class PreviewWidget;
class QPushButton;
class QSpinBox;
class QTextEdit;
class QTimer;
class QWidget;

class MainWindow : public QMainWindow {
  Q_OBJECT

 public:
  MainWindow();
  ~MainWindow() override;

 private:
  QWidget* CreateCentralWidget();
  QWidget* CreateConnectionPanel();
  QWidget* CreatePreviewPanel();
  QWidget* CreateStatusPanel();
  QWidget* CreateControlsPanel();

  void AppendLog(const QString& message);
  void UpdateButtonStates();
  void UpdateDaemonEndpoint();
  void HandleConnectClicked();
  void HandleScreenshotClicked();
  void HandleRecordStartClicked();
  void HandleRecordStopClicked();
  void PollSessionInfo();
  void HandlePreviewKey(quint32 scan_code, bool pressed);
  void HandlePreviewMouseButton(const QPoint& remote_point, Qt::MouseButton button, bool pressed);
  void HandlePreviewMouseMove(const QPoint& remote_point, Qt::MouseButtons buttons);
  void SendMouseCommand(const QPoint& remote_point, int button_mask, const QString& action);

  QLineEdit* daemon_host_input_;
  QSpinBox* daemon_port_input_;
  QLineEdit* host_input_;
  QSpinBox* port_input_;
  QLineEdit* user_input_;
  QPushButton* connect_button_;
  PreviewWidget* preview_label_;
  QLabel* connection_state_label_;
  QLabel* session_state_label_;
  QTextEdit* event_log_;
  QPushButton* screenshot_button_;
  QPushButton* start_record_button_;
  QPushButton* stop_record_button_;
  QTimer* poll_timer_;
  DaemonClientQt* daemon_client_;
  QString session_id_;
  QSize remote_frame_size_;
};
