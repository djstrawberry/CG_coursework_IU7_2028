#include "SurpriseEffect.h"
#include <QRadialGradient>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <stdexcept>

namespace {
double smooth(double value) {
    value = std::clamp(value, 0.0, 1.0);
    return value * value * (3.0 - 2.0 * value);
}
}

SurpriseEffect::SurpriseEffect(const std::vector<EffectBody>& bodies, const EffectCamera& camera, double systemRadius)
    : m_initialCamera(camera), m_systemRadius(std::max(5.0, systemRadius)) {
    if (bodies.empty()) throw std::invalid_argument("В системе нет тел для сюрприза");
    uint32_t randomState = 0x7f21a8bdu;
    auto randomUnit = [&] {
        randomState = randomState * 1664525u + 1013904223u;
        return double(randomState) / 4294967296.0;
    };
    auto direction = [&] {
        const double vertical = 2.0 * randomUnit() - 1.0;
        const double azimuth = 2.0 * std::numbers::pi * randomUnit();
        const double horizontal = std::sqrt(std::max(0.0, 1.0 - vertical * vertical));
        return Point(horizontal * std::cos(azimuth), horizontal * std::sin(azimuth), vertical);
    };
    const size_t count = std::clamp(size_t(3200) / bodies.size(), size_t(12), size_t(280));
    m_particles.reserve(bodies.size() * count);
    for (const auto& body : bodies) {
        for (size_t index = 0; index < count; ++index) {
            const Point outward = direction();
            const Point origin = body.center + outward * (body.radius * std::cbrt(randomUnit()));
            const Point velocity = body.center.normalized() * (m_systemRadius * 0.35) +
                                   outward * (m_systemRadius * (0.25 + 0.75 * randomUnit()));
            const QColor color = QColor::fromRgbF(0.45 + body.color.redF() * 0.55,
                0.35 + body.color.greenF() * 0.65, 0.25 + body.color.blueF() * 0.75);
            m_particles.push_back({origin, velocity, color, 0.8 + randomUnit() * 2.0});
        }
    }
}

void SurpriseEffect::advance(double seconds) {
    if (!std::isfinite(seconds) || seconds < 0.0) throw std::invalid_argument("Некорректное время эффекта");
    m_time = std::min(4.8, m_time + seconds);
}

double SurpriseEffect::sceneOpacity() const { return 1.0 - smooth((m_time - 1.0) / 0.35); }

EffectCamera SurpriseEffect::camera() const {
    const double progress = smooth(m_time / 1.1);
    const double distance = std::max(m_systemRadius * 2.8,
        (m_initialCamera.position - m_initialCamera.target).length() * 1.15);
    const Point initialOffset = m_initialCamera.position - m_initialCamera.target;
    const Point initialDirection = initialOffset.normalized();
    const Point destinationDirection = Point(0.0, -0.65, 1.0).normalized();
    const double alignment = std::clamp(initialDirection.dot(destinationDirection), -1.0, 1.0);
    Point tangent = (destinationDirection - initialDirection * alignment).normalized();
    if (tangent.length() < 1e-6) {
        tangent = initialDirection.cross(Point(0, 0, 1)).normalized();
        if (tangent.length() < 1e-6) tangent = Point::right();
    }
    const double angle = std::acos(alignment) * progress;
    const Point direction = initialDirection * std::cos(angle) + tangent * std::sin(angle);
    const Point target = m_initialCamera.target * (1.0 - progress);
    const double radius = initialOffset.length() * (1.0 - progress) + distance * progress;
    return {target + direction * radius, target, m_initialCamera.fov * (1.0 - progress) + 60.0 * progress};
}

void SurpriseEffect::paint(QPainter& painter, const QSize& size) const {
    if (size.isEmpty() || m_time < 1.0 || isFinished()) return;
    const auto view = camera();
    const Point forward = (view.target - view.position).normalized();
    Point right = forward.cross(Point(0, 0, 1)).normalized();
    if (right.length() < 1e-6) right = Point::right();
    const Point up = right.cross(forward).normalized();
    const double scale = std::min(size.width(), size.height()) / (2.0 * std::tan(view.fov * std::numbers::pi / 360.0));
    auto project = [&](const Point& world, QPointF& screen) {
        const Point relative = world - view.position;
        const double depth = relative.dot(forward);
        if (depth <= 0.1) return false;
        screen = QPointF(size.width() * 0.5 + relative.dot(right) * scale / depth,
                         size.height() * 0.5 - relative.dot(up) * scale / depth);
        return true;
    };
    const double age = m_time - 1.0;
    if (m_time < 3.1) {
        painter.save();
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setCompositionMode(QPainter::CompositionMode_Plus);
        const double visibility = smooth(age / 0.15) * (1.0 - smooth((age - 1.3) / 0.8));
        for (const auto& particle : m_particles) {
            const double travel = age + age * age * 0.3;
            QPointF screen;
            if (!project(particle.origin + particle.velocity * travel, screen)) continue;
            if (screen.x() < -20 || screen.y() < -20 || screen.x() > size.width() + 20 || screen.y() > size.height() + 20) continue;
            QColor color = particle.color;
            color.setAlphaF(visibility * 0.8);
            QPointF previous;
            if (project(particle.origin + particle.velocity * std::max(0.0, travel - 0.06), previous)) {
                painter.setPen(QPen(color, particle.size * 0.65, Qt::SolidLine, Qt::RoundCap));
                painter.drawLine(previous, screen);
            }
            painter.setPen(Qt::NoPen);
            painter.setBrush(color);
            painter.drawEllipse(screen, particle.size, particle.size);
        }
        QPointF center;
        if (project(Point{}, center)) {
            const double radius = std::min(size.width(), size.height()) * (0.1 + age * 0.35);
            QRadialGradient glow(center, radius);
            glow.setColorAt(0, QColor(255, 242, 220, int(130 * visibility)));
            glow.setColorAt(0.25, QColor(255, 175, 85, int(70 * visibility)));
            glow.setColorAt(1, QColor(255, 120, 40, 0));
            painter.setBrush(glow);
            painter.drawEllipse(center, radius, radius);
        }
        painter.restore();
    }
    const double flash = smooth((m_time - 2.2) / 0.9) * (1.0 - smooth((m_time - 3.35) / 1.45));
    if (flash > 0) painter.fillRect(QRect(QPoint{}, size), QColor(255, 255, 255, int(std::round(255 * flash))));
}
