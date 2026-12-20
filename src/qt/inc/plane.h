#pragma once

#include <QWidget>
#include <QPoint>
#include <QGraphicsScene>
#include <memory>
#include "../../strategies/effects/BaseEffectStrategy.h"

class BasePainter;

class Plane : public QWidget {
    Q_OBJECT

public:
    Plane(QWidget *parent = nullptr);
    ~Plane() override = default;
    size_t pickBodyAt(const QPointF& position) const;
    void setEffect(std::unique_ptr<BaseEffectStrategy> effect);
    void advanceEffect(double seconds);
    bool hasEffect() const { return bool(m_effect); }

signals:
    void cameraChanged();
    void bodyPicked(qulonglong id);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    void updatePainterSize();

    QPoint m_lastMousePos;
    QPoint m_pressPosition;
    bool m_dragged = false;
    std::shared_ptr<QGraphicsScene> m_scene;
    std::shared_ptr<BasePainter> m_painter;
    std::unique_ptr<BaseEffectStrategy> m_effect;
};
