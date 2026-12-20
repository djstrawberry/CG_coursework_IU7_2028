#pragma once

#include "BaseEffectStrategy.h"
#include <QColor>
#include <vector>

struct EffectBody {
    Point center;
    double radius;
    QColor color;
};

class SurpriseEffect final : public BaseEffectStrategy {
    struct Particle {
        Point origin;
        Point velocity;
        QColor color;
        double size;
    };
    std::vector<Particle> m_particles;
    EffectCamera m_initialCamera;
    double m_systemRadius;
    double m_time = 0.0;

public:
    SurpriseEffect(const std::vector<EffectBody>& bodies, const EffectCamera& camera, double systemRadius);
    void advance(double seconds) override;
    double sceneOpacity() const override;
    EffectCamera camera() const override;
    void paint(QPainter& painter, const QSize& size) const override;
    bool isFinished() const override { return m_time >= 4.8; }
};
