#include "DefaultRenderStrategy.h"
#include "../../../component/primitive/visible/model/impl/SphereImpl.h"
#include "../../../component/primitive/invisible/camera/impl/CameraImpl.h"
#include "../../../factories/draw/products/BasePainter.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace {
double edge(double firstX, double firstY, double secondX, double secondY, double x, double y) {
    return (secondX - firstX) * (y - firstY) - (secondY - firstY) * (x - firstX);
}
uint32_t rgb(double red, double green, double blue) {
    auto channel = [](double value) { return static_cast<uint32_t>(std::clamp(value, 0.0, 1.0) * 255.0); };
    return 0xff000000u | (channel(red) << 16) | (channel(green) << 8) | channel(blue);
}
}

void DefaultRenderStrategy::beginScene() {
    m_width = m_height = 0;
    m_pixels.clear();
    m_depth.clear();
    m_selection.clear();
    m_emission.clear();
}

void DefaultRenderStrategy::ensureFrame(size_t width, size_t height, const CameraImpl& camera) {
    if (m_width == width && m_height == height) return;
    m_width = width;
    m_height = height;
    m_pixels.assign(width * height, 0xff080d18u);
    m_depth.assign(width * height, std::numeric_limits<double>::infinity());
    m_selection.assign(width * height, 0);
    m_emission.assign(width * height, 0);
    drawStarfield(camera);
}

void DefaultRenderStrategy::drawStarfield(const CameraImpl& camera) {
    struct BackgroundStar {
        Point direction;
        std::array<double, 3> color;
    };
    static const auto stars = [] {
        std::array<BackgroundStar, 2600> result;
        uint32_t randomState = 0x4a27b19du;
        auto randomUnit = [&randomState] {
            randomState = randomState * 1664525u + 1013904223u;
            return double(randomState) / 4294967296.0;
        };
        for (size_t index = 0; index < result.size(); ++index) {
            const double height = randomUnit() * 2.0 - 1.0;
            const double azimuth = randomUnit() * 2.0 * std::numbers::pi;
            const double radius = std::sqrt(std::max(0.0, 1.0 - height * height));
            result[index] = {Point(radius * std::cos(azimuth), radius * std::sin(azimuth), height),
                index % 5 == 0 ? std::array<double, 3>{190, 205, 225} : std::array<double, 3>{85, 105, 135}};
        }
        return result;
    }();
    const Point forward = (camera.getTarget() - camera.getPosition()).normalized();
    Point right = forward.cross(Point(0, 0, 1)).normalized();
    if (right.length() < 1e-6) right = Point::right();
    const Point up = right.cross(forward).normalized();
    const double scale = double(std::min(m_width, m_height)) /
        (2.0 * std::tan(camera.getFov() * std::numbers::pi / 360.0));
    for (const auto& star : stars) {
        const double depth = star.direction.dot(forward);
        if (depth <= 1e-6) continue;
        const double screenX = m_width * 0.5 + star.direction.dot(right) * scale / depth;
        const double screenY = m_height * 0.5 - star.direction.dot(up) * scale / depth;
        if (screenX < -1.0 || screenY < -1.0 || screenX >= m_width || screenY >= m_height) continue;
        const int pixelX = static_cast<int>(std::floor(screenX));
        const int pixelY = static_cast<int>(std::floor(screenY));
        const double fractionX = screenX - pixelX;
        const double fractionY = screenY - pixelY;
        for (int row = 0; row < 2; ++row)
            for (int column = 0; column < 2; ++column) {
                const int targetX = pixelX + column;
                const int targetY = pixelY + row;
                if (targetX < 0 || targetY < 0 || targetX >= int(m_width) || targetY >= int(m_height)) continue;
                const double weight = (column == 0 ? 1.0 - fractionX : fractionX) *
                                      (row == 0 ? 1.0 - fractionY : fractionY);
                auto& pixel = m_pixels[size_t(targetY) * m_width + size_t(targetX)];
                const uint32_t red = std::min(255u, ((pixel >> 16) & 255u) + uint32_t(star.color[0] * weight));
                const uint32_t green = std::min(255u, ((pixel >> 8) & 255u) + uint32_t(star.color[1] * weight));
                const uint32_t blue = std::min(255u, (pixel & 255u) + uint32_t(star.color[2] * weight));
                pixel = 0xff000000u | (red << 16) | (green << 8) | blue;
            }
    }
}

void DefaultRenderStrategy::setLight(const Point& position, const std::vector<float>& color) {
    m_lightPosition = position;
    for (size_t index = 0; index < std::min(color.size(), m_lightColor.size()); ++index)
        m_lightColor[index] = std::max(0.0f, color[index]);
}

uint32_t DefaultRenderStrategy::shade(const SphereImpl& sphere, const Point& world, const Point& camera) const {
    const Material material = sphere.getMaterial();
    const Point normal = (world - sphere.getCenter()).normalized();
    const Point view = (camera - world).normalized();
    if (material.isStar()) {
        const double cosine = std::max(0.0, normal.dot(view));
        const double emission = std::pow(0.5 + 0.5 * cosine, 1.0 / 2.2);
        return rgb(material.r() * emission, material.g() * emission, material.b() * emission);
    }
    const double tiltedY = normal.getY() * std::cos(sphere.getAxialTilt()) + normal.getZ() * std::sin(sphere.getAxialTilt());
    const double tiltedZ = -normal.getY() * std::sin(sphere.getAxialTilt()) + normal.getZ() * std::cos(sphere.getAxialTilt());
    const double longitude = std::atan2(tiltedY, normal.getX()) - sphere.getSpinAngle();
    const double latitude = std::asin(std::clamp(tiltedZ, -1.0, 1.0));
    double pattern = 1.0;
    if (material.surfaceType() == 1)
        pattern = 0.75 + 0.25 * std::sin(24.0 * latitude + 0.8 * std::sin(3.0 * longitude));
    else if (material.surfaceType() == 2)
        pattern = 0.88 + 0.12 * std::sin(9.0 * longitude + 5.0 * std::sin(7.0 * latitude));
    else
        pattern = 0.82 + 0.18 * std::sin(5.0 * longitude + 3.0 * std::sin(6.0 * latitude)) * std::cos(7.0 * latitude);
    const Point light = (m_lightPosition - world).normalized();
    const double diffuse = std::max(0.0, normal.dot(light));
    const Point reflection = normal * (2.0 * diffuse) - light;
    const double specular = diffuse > 0.0
        ? material.specular() * std::pow(std::max(0.0, reflection.dot(view)), material.shininess()) : 0.0;
    const double ambient = material.ambient() * 0.35;
    const double direct = material.diffuse() * diffuse;
    return rgb(material.r() * pattern * ambient + m_lightColor[0] * m_lightColor[3] * (material.r() * pattern * direct + specular),
               material.g() * pattern * ambient + m_lightColor[1] * m_lightColor[3] * (material.g() * pattern * direct + specular),
               material.b() * pattern * ambient + m_lightColor[2] * m_lightColor[3] * (material.b() * pattern * direct + specular));
}

void DefaultRenderStrategy::rasterize(const std::array<RasterVertex, 3>& triangle,
                                     const SphereImpl& sphere, const Point& camera) {
    std::array<double, 3> screenX, screenY;
    for (size_t corner = 0; corner < 3; ++corner) {
        screenX[corner] = triangle[corner].numeratorX / triangle[corner].depth;
        screenY[corner] = triangle[corner].numeratorY / triangle[corner].depth;
    }
    const double area = edge(screenX[0], screenY[0], screenX[1], screenY[1], screenX[2], screenY[2]);
    if (!std::isfinite(area) || std::abs(area) < 1e-9) return;
    const double left = std::max(0.0, *std::min_element(screenX.begin(), screenX.end()));
    const double right = std::min(double(m_width - 1), *std::max_element(screenX.begin(), screenX.end()));
    const double top = std::max(0.0, *std::min_element(screenY.begin(), screenY.end()));
    const double bottom = std::min(double(m_height - 1), *std::max_element(screenY.begin(), screenY.end()));
    if (left > right || top > bottom) return;
    for (int y = static_cast<int>(top); y <= static_cast<int>(bottom); ++y) {
        for (int x = static_cast<int>(left); x <= static_cast<int>(right); ++x) {
            double first = edge(screenX[1], screenY[1], screenX[2], screenY[2], x + 0.5, y + 0.5) / area;
            double second = edge(screenX[2], screenY[2], screenX[0], screenY[0], x + 0.5, y + 0.5) / area;
            double third = 1.0 - first - second;
            if (first < -1e-9 || second < -1e-9 || third < -1e-9) continue;
            first /= triangle[0].depth;
            second /= triangle[1].depth;
            third /= triangle[2].depth;
            const double inverseDepth = first + second + third;
            if (inverseDepth <= 0.0) continue;
            const double depth = 1.0 / inverseDepth;
            const size_t offset = size_t(y) * m_width + size_t(x);
            if (depth >= m_depth[offset]) continue;
            const Point world = (triangle[0].world * first + triangle[1].world * second + triangle[2].world * third) * depth;
            m_depth[offset] = depth;
            m_pixels[offset] = shade(sphere, world, camera);
            m_selection[offset] = sphere.isSelected();
            m_emission[offset] = sphere.getMaterial().isStar() ? m_pixels[offset] : 0;
        }
    }
}

void DefaultRenderStrategy::drawOrbit(const SphereImpl& sphere, const CameraImpl& camera) {
    if (!sphere.hasOrbit()) return;
    const Point forward = (camera.getTarget() - camera.getPosition()).normalized();
    Point right = forward.cross(Point(0, 0, 1)).normalized();
    if (right.length() < 1e-6) right = Point::right();
    const Point up = right.cross(forward).normalized();
    const double scale = double(std::min(m_width, m_height)) / (2.0 * std::tan(camera.getFov() * std::numbers::pi / 360.0));
    const Point focus = sphere.getCenter() - sphere.getOrbit().position();
    Point previous;
    bool previousValid = false;
    for (int segment = 0; segment <= 256; ++segment) {
        auto orbit = sphere.getOrbit();
        orbit.meanAnomaly = segment * 2.0 * std::numbers::pi / 256.0;
        const Point relative = focus + orbit.position() - camera.getPosition();
        const double depth = relative.dot(forward);
        if (depth < 0.1) { previousValid = false; continue; }
        Point current(m_width * 0.5 + relative.dot(right) * scale / depth,
                      m_height * 0.5 - relative.dot(up) * scale / depth, depth);
        if (previousValid) {
            const double extent = std::max(std::abs(current.getX() - previous.getX()), std::abs(current.getY() - previous.getY()));
            const int steps = static_cast<int>(std::min(2.0 * std::max(m_width, m_height), std::ceil(extent)));
            for (int step = 0; step <= steps; ++step) {
                const double weight = steps == 0 ? 0.0 : double(step) / steps;
                const double x = previous.getX() + (current.getX() - previous.getX()) * weight;
                const double y = previous.getY() + (current.getY() - previous.getY()) * weight;
                if (x < 0 || y < 0 || x >= m_width || y >= m_height) continue;
                const double lineDepth = 1.0 / ((1.0 - weight) / previous.getZ() + weight / current.getZ());
                const size_t offset = size_t(y) * m_width + size_t(x);
                if (lineDepth < m_depth[offset]) {
                    m_depth[offset] = lineDepth;
                    m_pixels[offset] = 0xff30475fu;
                    m_selection[offset] = 0;
                    m_emission[offset] = 0;
                }
            }
        }
        previous = current;
        previousValid = true;
    }
}

void DefaultRenderStrategy::renderSphere(const SphereImpl& sphere, std::vector<Point> projected,
    const std::shared_ptr<CameraImpl>& camera, size_t width, size_t height) {
    if (!camera || width == 0 || height == 0 || projected.empty()) return;
    ensureFrame(width, height, *camera);
    const double horizontal = double(std::min(width, height)) / width;
    const double vertical = double(std::min(width, height)) / height;
    for (auto& point : projected) {
        point.setX((point.getX() - width / 2.0) * horizontal + width / 2.0);
        point.setY((point.getY() - height / 2.0) * vertical + height / 2.0);
    }
    if (m_showOrbits) drawOrbit(sphere, *camera);
    const auto& vertices = sphere.getVertices();
    if (vertices.size() != projected.size()) return;
    for (const auto& indices : sphere.getTriangles()) {
        std::vector<RasterVertex> polygon;
        for (size_t index : indices) {
            const auto& point = projected[index];
            polygon.push_back({point.getX() * point.getZ(), point.getY() * point.getZ(), point.getZ(), vertices[index].getPosition()});
        }
        const Point center = (polygon[0].world + polygon[1].world + polygon[2].world) / 3.0;
        if ((center - sphere.getCenter()).dot(camera->getPosition() - center) <= 0.0) continue;
        std::vector<RasterVertex> clipped;
        for (size_t corner = 0; corner < polygon.size(); ++corner) {
            const auto& first = polygon[corner];
            const auto& second = polygon[(corner + 1) % polygon.size()];
            const bool inside = first.depth >= 0.1;
            const bool nextInside = second.depth >= 0.1;
            if (inside) clipped.push_back(first);
            if (inside != nextInside) {
                const double weight = (0.1 - first.depth) / (second.depth - first.depth);
                clipped.push_back({first.numeratorX + (second.numeratorX - first.numeratorX) * weight,
                                   first.numeratorY + (second.numeratorY - first.numeratorY) * weight,
                                   0.1, first.world + (second.world - first.world) * weight});
            }
        }
        for (size_t corner = 1; corner + 1 < clipped.size(); ++corner)
            rasterize({clipped[0], clipped[corner], clipped[corner + 1]}, sphere, camera->getPosition());
    }
}

void DefaultRenderStrategy::applyStellarGlow() {
    if (std::none_of(m_emission.begin(), m_emission.end(), [](uint32_t pixel) { return pixel != 0; })) return;
    constexpr size_t reduction = 4;
    constexpr int radius = 5;
    const size_t width = (m_width + reduction - 1) / reduction;
    const size_t height = (m_height + reduction - 1) / reduction;
    using GlowColor = std::array<double, 3>;
    std::vector<GlowColor> glow(width * height, GlowColor{});
    std::vector<GlowColor> temporary(width * height, GlowColor{});
    for (size_t pixelY = 0; pixelY < m_height; ++pixelY)
        for (size_t pixelX = 0; pixelX < m_width; ++pixelX) {
            const uint32_t emission = m_emission[pixelY * m_width + pixelX];
            if (emission == 0) continue;
            auto& color = glow[(pixelY / reduction) * width + pixelX / reduction];
            color[0] += ((emission >> 16) & 255u) / double(reduction * reduction);
            color[1] += ((emission >> 8) & 255u) / double(reduction * reduction);
            color[2] += (emission & 255u) / double(reduction * reduction);
        }
    auto blur = [&](bool horizontal) {
        const size_t lines = horizontal ? height : width;
        const size_t length = horizontal ? width : height;
        auto offset = [&](size_t line, size_t position) { return horizontal ? line * width + position : position * width + line; };
        for (size_t line = 0; line < lines; ++line) {
            GlowColor sum{};
            for (size_t position = 0; position <= std::min(size_t(radius), length - 1); ++position)
                for (size_t channel = 0; channel < 3; ++channel) sum[channel] += glow[offset(line, position)][channel];
            for (size_t position = 0; position < length; ++position) {
                for (size_t channel = 0; channel < 3; ++channel) {
                    temporary[offset(line, position)][channel] = sum[channel] / (2 * radius + 1);
                    if (position >= size_t(radius)) sum[channel] -= glow[offset(line, position - radius)][channel];
                    if (position + radius + 1 < length) sum[channel] += glow[offset(line, position + radius + 1)][channel];
                }
            }
        }
        glow.swap(temporary);
    };
    for (int pass = 0; pass < 3; ++pass) { blur(true); blur(false); }
    for (size_t pixelY = 0; pixelY < m_height; ++pixelY)
        for (size_t pixelX = 0; pixelX < m_width; ++pixelX) {
            const size_t offset = pixelY * m_width + pixelX;
            if (std::isfinite(m_depth[offset])) continue;
            const double sampleX = std::max(0.0, (pixelX + 0.5) / reduction - 0.5);
            const double sampleY = std::max(0.0, (pixelY + 0.5) / reduction - 0.5);
            const size_t left = std::min(width - 1, size_t(sampleX));
            const size_t top = std::min(height - 1, size_t(sampleY));
            const size_t right = std::min(width - 1, left + 1);
            const size_t bottom = std::min(height - 1, top + 1);
            const double fractionX = sampleX - left;
            const double fractionY = sampleY - top;
            GlowColor color{};
            for (size_t channel = 0; channel < 3; ++channel)
                color[channel] = glow[top * width + left][channel] * (1 - fractionX) * (1 - fractionY) +
                                 glow[top * width + right][channel] * fractionX * (1 - fractionY) +
                                 glow[bottom * width + left][channel] * (1 - fractionX) * fractionY +
                                 glow[bottom * width + right][channel] * fractionX * fractionY;
            const uint32_t pixel = m_pixels[offset];
            const uint32_t red = std::min(255u, ((pixel >> 16) & 255u) + uint32_t(color[0] * 0.65 + 0.5));
            const uint32_t green = std::min(255u, ((pixel >> 8) & 255u) + uint32_t(color[1] * 0.65 + 0.5));
            const uint32_t blue = std::min(255u, (pixel & 255u) + uint32_t(color[2] * 0.65 + 0.5));
            m_pixels[offset] = 0xff000000u | (red << 16) | (green << 8) | blue;
        }
}

void DefaultRenderStrategy::flushScene(std::shared_ptr<BasePainter> painter) {
    applyStellarGlow();
    for (size_t pixelY = 1; pixelY + 1 < m_height; ++pixelY)
        for (size_t pixelX = 1; pixelX + 1 < m_width; ++pixelX) {
            const size_t offset = pixelY * m_width + pixelX;
            if (m_selection[offset] && (!m_selection[offset - 1] || !m_selection[offset + 1] ||
                !m_selection[offset - m_width] || !m_selection[offset + m_width]))
                m_pixels[offset] = 0xffffd166u;
        }
    if (painter && !m_pixels.empty()) painter->drawFrame(m_width, m_height, m_pixels);
}
