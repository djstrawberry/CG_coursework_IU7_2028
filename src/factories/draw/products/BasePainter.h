#pragma once

#include "../../../vector/Vec3.h"
#include <cstddef>
#include <cstdint>
#include <vector>

class BasePainter
{
protected:
    size_t m_width;
    size_t m_height;

public:
    BasePainter() = default;
    virtual ~BasePainter() = default;

    virtual void drawLine(const Vec3<double> &p1, const Vec3<double> &p2) = 0;
    virtual void drawLine(const double x1, const double y1, const double x2, const double y2) = 0;
    virtual void drawLine(const double x1, const double y1, const double x2, const double y2,
                          int r, int g, int b, int a = 255) = 0;

    virtual void drawFilledCircle(double x, double y, double radius,
                                  int r, int g, int b, int a = 255) = 0;
    virtual void drawCircleOutline(double x, double y, double radius,
                                   int r, int g, int b, int a = 255) = 0;
    virtual void drawShadedDisc(double x, double y, double radius,
                                int r, int g, int b,
                                double highlightDx, double highlightDy) = 0;
    virtual void drawGlow(double x, double y, double radius,
                          int r, int g, int b, float intensity) = 0;
    virtual void drawFilledTriangle(double x0, double y0,
                                    double x1, double y1,
                                    double x2, double y2,
                                    int r, int g, int b, int a = 255) = 0;
    virtual void drawGouraudTriangle(double x0, double y0, double x1, double y1, double x2, double y2,
                                 int r0, int g0, int b0,
                                 int r1, int g1, int b1,
                                 int r2, int g2, int b2,
                                 int a) = 0;

    virtual void clear() = 0;
    virtual void drawFrame(size_t width, size_t height, const std::vector<uint32_t>& pixels) = 0;

    virtual size_t getWidth() const noexcept = 0;
    virtual size_t getHeight() const noexcept = 0;
};
