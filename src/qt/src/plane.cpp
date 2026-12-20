#include "../inc/plane.h"
#include "../../managers/ManagerProvider.h"
#include "../../managers/draw/DrawManager.h"
#include "../../managers/camera/CameraManager.h"
#include "../../managers/scene/SceneManager.h"
#include "../../commands/object/ObjectCommand.h"
#include "../../factories/draw/qt/QtDrawFactory.h"
#include "../../factories/draw/products/BasePainter.h"
#include "../../factories/draw/qt/products/QtPainter.h"
#include <QPainter>
#include <QMouseEvent>
#include <QResizeEvent>
#include <cmath>
#include <numbers>
#include "../../commands/camera/CameraCommand.h"
#include "../../facade/Facade.h"

Plane::Plane(QWidget *parent) : QWidget(parent) {
    setMinimumSize(400, 400);
    setAttribute(Qt::WA_OpaquePaintEvent);

    m_scene = std::make_shared<QGraphicsScene>();
    m_scene->setSceneRect(0, 0, width(), height());

    auto factory = std::make_shared<QtDrawFactory>(m_scene);
    auto painter = factory->createPainter();
    m_painter = std::unique_ptr<BasePainter>(std::move(painter));
    ManagerProvider::getDrawManager()->setPainter(m_painter);
    updatePainterSize();
}

void Plane::updatePainterSize() {
    if (!m_painter || !m_scene)
        return;

    m_scene->setSceneRect(0, 0, width(), height());

    if (auto* qtPainter = dynamic_cast<QtPainter*>(m_painter.get())) {
        qtPainter->setWidth(static_cast<size_t>(width()));
        qtPainter->setHeight(static_cast<size_t>(height()));
    }
}

void Plane::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    updatePainterSize();
}

void Plane::paintEvent(QPaintEvent *event) {
    (void)event;
    QPainter painter(this);

    painter.fillRect(rect(), m_effect ? Qt::black : QColor(10, 10, 15));

    updatePainterSize();
    const double opacity = m_effect ? m_effect->sceneOpacity() : 1.0;
    if (opacity > 0) {
        ManagerProvider::getDrawManager()->draw();
        painter.save();
        painter.setOpacity(opacity);
        m_scene->render(&painter);
        painter.restore();
    }
    if (m_effect) {
        m_effect->paint(painter, size());
        return;
    }
    auto manager = ManagerProvider::getSceneManager();
    auto body = manager->getObject(manager->getSelectedBody());
    auto camera = ManagerProvider::getCameraManager()->getActiveCamera();
    if (body && camera) {
        const Point forward = (camera->getTarget() - camera->getPosition()).normalized();
        Point right = forward.cross(Point(0, 0, 1)).normalized();
        if (right.length() < 1e-6) right = Point::right();
        const Point up = right.cross(forward).normalized();
        const Point relative = body->getCenter() - camera->getPosition();
        const double depth = relative.dot(forward);
        if (depth > 0.1 && manager->pickBody(camera->getPosition(), relative) == manager->getSelectedBody()) {
            const double scale = std::min(width(), height()) / (2.0 * std::tan(camera->getFov() * std::numbers::pi / 360.0));
            const double radius = manager->getBodyParameters(manager->getSelectedBody()).radius * scale / depth;
            const double centerX = width() * 0.5 + relative.dot(right) * scale / depth;
            const double centerY = height() * 0.5 - relative.dot(up) * scale / depth;
            if (centerX + radius >= 0 && centerX - radius < width() && centerY + radius >= 0 && centerY - radius < height()) {
                const QString label = QString::fromStdString(manager->getObjectName(manager->getSelectedBody()));
                const int labelWidth = std::min(width() - 16, painter.fontMetrics().horizontalAdvance(label) + 16);
                const double labelX = std::clamp(centerX + radius + 10.0, 8.0, double(width() - labelWidth - 8));
                const double labelY = std::clamp(centerY - radius - 25.0, 8.0, double(height() - 32));
                painter.setPen(QColor(255, 209, 102));
                painter.setBrush(QColor(10, 18, 30, 230));
                painter.drawRoundedRect(QRectF(labelX, labelY, labelWidth, 25), 4, 4);
                painter.drawText(QRectF(labelX + 8, labelY, labelWidth - 16, 25), Qt::AlignVCenter,
                    painter.fontMetrics().elidedText(label, Qt::ElideRight, labelWidth - 16));
            }
        }
    }
}

void Plane::setEffect(std::unique_ptr<BaseEffectStrategy> effect) {
    m_effect = std::move(effect);
    update();
}

void Plane::advanceEffect(double seconds) {
    if (!m_effect) return;
    m_effect->advance(seconds);
    const auto camera = m_effect->camera();
    Facade{}.execute(std::make_shared<SetActiveCameraDetailsCommand>(camera.position, camera.target, camera.fov));
    update();
}

void Plane::mousePressEvent(QMouseEvent *event) {
    if (m_effect) return;
    m_lastMousePos = event->pos();
    m_pressPosition = event->pos();
    m_dragged = false;
}

size_t Plane::pickBodyAt(const QPointF& position) const {
    if (m_effect) return std::numeric_limits<size_t>::max();
    auto camera = ManagerProvider::getCameraManager()->getActiveCamera();
    if (!camera) return std::numeric_limits<size_t>::max();
    const Point forward = (camera->getTarget() - camera->getPosition()).normalized();
    Point right = forward.cross(Point(0, 0, 1)).normalized();
    if (right.length() < 1e-6) right = Point::right();
    const Point up = right.cross(forward).normalized();
    const double scale = std::min(width(), height()) / (2.0 * std::tan(camera->getFov() * std::numbers::pi / 360.0));
    const Point ray = forward + right * ((position.x() - width() * 0.5) / scale)
                             - up * ((position.y() - height() * 0.5) / scale);
    return ManagerProvider::getSceneManager()->pickBody(camera->getPosition(), ray);
}

void Plane::mouseReleaseEvent(QMouseEvent* event) {
    if (m_effect) return;
    if (event->button() == Qt::LeftButton && !m_dragged && (event->pos() - m_pressPosition).manhattanLength() < 4) {
        const size_t id = pickBodyAt(event->position());
        Facade{}.execute(std::make_shared<SelectBodyCommand>(id));
        emit bodyPicked(static_cast<qulonglong>(id));
        update();
    }
}

void Plane::mouseMoveEvent(QMouseEvent *event) {
    if (m_effect) return;
    if ((event->pos() - m_pressPosition).manhattanLength() >= 4) m_dragged = true;
    if (event->buttons() & (Qt::LeftButton | Qt::RightButton)) {
        int dx = event->position().x() - m_lastMousePos.x();
        int dy = event->position().y() - m_lastMousePos.y();

        auto camera = ManagerProvider::getCameraManager()->getActiveCamera();
        if (camera) {
            const Point target = camera->getTarget();
            const Point relative = camera->getPosition() - target;
            const double radius = std::max(0.1, relative.length());
            Point position;
            Point newTarget = target;
            if (event->buttons() & Qt::LeftButton) {
                const double theta = std::atan2(relative.getY(), relative.getX()) - dx * 0.01;
                const double phi = std::clamp(std::acos(std::clamp(relative.getZ() / radius, -1.0, 1.0)) - dy * 0.01, 0.02, M_PI - 0.02);
                position = target + Point(radius * std::sin(phi) * std::cos(theta),
                                          radius * std::sin(phi) * std::sin(theta), radius * std::cos(phi));
            } else {
                Facade{}.execute(std::make_shared<TrackBodyCommand>(std::nullopt));
                const Point forward = (target - camera->getPosition()).normalized();
                const Point right = forward.cross(Point(0, 0, 1)).normalized();
                const Point up = right.cross(forward).normalized();
                const Point offset = (right * (-dx) + up * dy) * (radius * 0.002);
                position = camera->getPosition() + offset;
                newTarget = target + offset;
            }
            Facade{}.execute(std::make_shared<SetActiveCameraDetailsCommand>(position, newTarget, camera->getFov()));
            emit cameraChanged();
            update();
        }

        m_lastMousePos = event->pos();
    }
}

void Plane::wheelEvent(QWheelEvent* event)
{
    if (m_effect) return;
    double delta = event->angleDelta().y() / 120.0;
    auto cameraManager = ManagerProvider::getCameraManager();
    auto camera = cameraManager->getActiveCamera();
    if (camera) {
        const Point relative = camera->getPosition() - camera->getTarget();
        const double distance = std::clamp(relative.length() * std::exp(-delta * 0.12), 0.3, 3000.0);
        Facade{}.execute(std::make_shared<SetActiveCameraDetailsCommand>(
            camera->getTarget() + relative.normalized() * distance, camera->getTarget(), camera->getFov()));
        emit cameraChanged();
        update(); 
    }
}
