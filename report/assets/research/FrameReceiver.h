#pragma once
#include "factories/draw/products/BasePainter.h"
#include <stdexcept>

// A non-owning, constant-time output endpoint. No Qt images and no pixel copy.
class FrameReceiver : public BasePainter {
    bool m_received = false;
    uint32_t m_sample = 0;
public:
    FrameReceiver(size_t width, size_t height) { m_width = width; m_height = height; }
    void clear() override { m_received = false; }
    void drawFrame(size_t width, size_t height, const std::vector<uint32_t>& pixels) override {
        if (width != m_width || height != m_height || pixels.size() != width * height || pixels.empty())
            throw std::runtime_error("Invalid framebuffer");
        m_received = true;
        m_sample = pixels.front() ^ pixels[pixels.size() / 2] ^ pixels.back();
    }
    bool received() const { return m_received; }
    uint32_t sample() const { return m_sample; }
    size_t getWidth() const noexcept override { return m_width; }
    size_t getHeight() const noexcept override { return m_height; }

    // This raster pipeline must deliver one complete framebuffer, not primitives.
    void drawLine(const Vec3<double>&, const Vec3<double>&) override { unexpected(); }
    void drawLine(double, double, double, double) override { unexpected(); }
    void drawLine(double, double, double, double, int, int, int, int) override { unexpected(); }
    void drawFilledCircle(double, double, double, int, int, int, int) override { unexpected(); }
    void drawCircleOutline(double, double, double, int, int, int, int) override { unexpected(); }
    void drawShadedDisc(double, double, double, int, int, int, double, double) override { unexpected(); }
    void drawGlow(double, double, double, int, int, int, float) override { unexpected(); }
    void drawFilledTriangle(double, double, double, double, double, double, int, int, int, int) override { unexpected(); }
    void drawGouraudTriangle(double, double, double, double, double, double,
                            int, int, int, int, int, int, int, int, int, int) override { unexpected(); }
private:
    [[noreturn]] static void unexpected() { throw std::runtime_error("Unexpected primitive output"); }
};
