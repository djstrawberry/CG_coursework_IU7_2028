#pragma once

#include "../BaseRenderStrategy.h"
#include "../../../materials/Material.h"
#include <array>
#include <cstdint>

class DefaultRenderStrategy : public BaseRenderStrategy {
    struct RasterVertex {
        double numeratorX;
        double numeratorY;
        double depth;
        Point world;
    };
    size_t m_width = 0;
    size_t m_height = 0;
    std::vector<uint32_t> m_pixels;
    std::vector<double> m_depth;
    std::vector<uint8_t> m_selection;
    std::vector<uint32_t> m_emission;
    bool m_showOrbits = true;
    Point m_lightPosition;
    std::array<float, 4> m_lightColor{1.0f, 1.0f, 1.0f, 1.0f};
    void ensureFrame(size_t width, size_t height, const CameraImpl& camera);
    void drawStarfield(const CameraImpl& camera);
    void applyStellarGlow();
    uint32_t shade(const SphereImpl& sphere, const Point& world, const Point& camera) const;
    void rasterize(const std::array<RasterVertex, 3>& triangle,
                   const SphereImpl& sphere, const Point& camera);
    void drawOrbit(const SphereImpl& sphere, const CameraImpl& camera);
public:
    void setShowOrbits(bool visible) override { m_showOrbits = visible; }
    void setLight(const Point& position, const std::vector<float>& color) override;
    void beginScene() override;
    void renderSphere(const SphereImpl& sphere, std::vector<Point> projected,
                      const std::shared_ptr<CameraImpl>& camera,
                      size_t width, size_t height) override;
    void flushScene(std::shared_ptr<BasePainter> painter) override;
};
