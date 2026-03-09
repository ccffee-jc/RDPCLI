#include "preview_widget.hpp"

#include <QKeyEvent>
#include <QMouseEvent>

PreviewWidget::PreviewWidget(QWidget* parent) : QLabel(parent) {
  setFocusPolicy(Qt::StrongFocus);
  setMouseTracking(true);
}

void PreviewWidget::setRemoteFrameSize(const QSize& size) {
  remote_frame_size_ = size;
}

void PreviewWidget::setKeyCallback(KeyCallback callback) {
  key_callback_ = std::move(callback);
}

void PreviewWidget::setMouseButtonCallback(MouseButtonCallback callback) {
  mouse_button_callback_ = std::move(callback);
}

void PreviewWidget::setMouseMoveCallback(MouseMoveCallback callback) {
  mouse_move_callback_ = std::move(callback);
}

void PreviewWidget::keyPressEvent(QKeyEvent* event) {
  if (key_callback_ != nullptr && event->nativeScanCode() != 0U) {
    key_callback_(event->nativeScanCode(), true);
  }
  QLabel::keyPressEvent(event);
}

void PreviewWidget::keyReleaseEvent(QKeyEvent* event) {
  if (key_callback_ != nullptr && event->nativeScanCode() != 0U) {
    key_callback_(event->nativeScanCode(), false);
  }
  QLabel::keyReleaseEvent(event);
}

void PreviewWidget::mousePressEvent(QMouseEvent* event) {
  setFocus();
  if (mouse_button_callback_ != nullptr) {
    mouse_button_callback_(MapPointToRemote(event->position().toPoint()), event->button(), true);
  }
  QLabel::mousePressEvent(event);
}

void PreviewWidget::mouseReleaseEvent(QMouseEvent* event) {
  if (mouse_button_callback_ != nullptr) {
    mouse_button_callback_(MapPointToRemote(event->position().toPoint()), event->button(), false);
  }
  QLabel::mouseReleaseEvent(event);
}

void PreviewWidget::mouseMoveEvent(QMouseEvent* event) {
  if (mouse_move_callback_ != nullptr) {
    mouse_move_callback_(MapPointToRemote(event->position().toPoint()), event->buttons());
  }
  QLabel::mouseMoveEvent(event);
}

QPoint PreviewWidget::MapPointToRemote(const QPoint& local_point) const {
  if (remote_frame_size_.width() <= 0 || remote_frame_size_.height() <= 0 || width() <= 0 || height() <= 0) {
    return local_point;
  }

  const int x = qBound(0, (local_point.x() * remote_frame_size_.width()) / width(), remote_frame_size_.width() - 1);
  const int y = qBound(0, (local_point.y() * remote_frame_size_.height()) / height(), remote_frame_size_.height() - 1);
  return QPoint(x, y);
}
