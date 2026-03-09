#pragma once

#include <functional>

#include <QLabel>
#include <QPoint>
#include <QSize>

class QKeyEvent;
class QMouseEvent;

class PreviewWidget : public QLabel {
 public:
  using KeyCallback = std::function<void(quint32 scan_code, bool pressed)>;
  using MouseButtonCallback =
      std::function<void(const QPoint& remote_point, Qt::MouseButton button, bool pressed)>;
  using MouseMoveCallback = std::function<void(const QPoint& remote_point, Qt::MouseButtons buttons)>;

  explicit PreviewWidget(QWidget* parent = nullptr);

  void setRemoteFrameSize(const QSize& size);
  void setKeyCallback(KeyCallback callback);
  void setMouseButtonCallback(MouseButtonCallback callback);
  void setMouseMoveCallback(MouseMoveCallback callback);

 protected:
  void keyPressEvent(QKeyEvent* event) override;
  void keyReleaseEvent(QKeyEvent* event) override;
  void mousePressEvent(QMouseEvent* event) override;
  void mouseReleaseEvent(QMouseEvent* event) override;
  void mouseMoveEvent(QMouseEvent* event) override;

 private:
  QPoint MapPointToRemote(const QPoint& local_point) const;

  QSize remote_frame_size_;
  KeyCallback key_callback_;
  MouseButtonCallback mouse_button_callback_;
  MouseMoveCallback mouse_move_callback_;
};
