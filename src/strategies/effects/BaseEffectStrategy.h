#pragma once

#include "../../point/Point.h"
#include <QPainter>
#include <QSize>

struct EffectCamera {
    Point position;
    Point target;
    double fov = 60.0;
};

class BaseEffectStrategy {
public:
    virtual ~BaseEffectStrategy() = default;
    virtual void advance(double seconds) = 0;
    virtual double sceneOpacity() const = 0;
    virtual EffectCamera camera() const = 0;
    virtual void paint(QPainter& painter, const QSize& size) const = 0;
    virtual bool isFinished() const = 0;
};
