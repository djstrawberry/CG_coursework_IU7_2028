#pragma once

#include "../../../../../point/Point.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

struct OrbitParameters {
    double semiMajorAxis = 20.0;
    double eccentricity = 0.2;
    double inclination = 0.0;
    double ascendingNode = 0.0;
    double periapsis = 0.0;
    double meanAnomaly = 0.0;
    double keplerConstant = 0.05;

    void validate() const {
        if (!std::isfinite(semiMajorAxis) || semiMajorAxis <= 0.0 ||
            !std::isfinite(eccentricity) || eccentricity < 0.0 || eccentricity >= 1.0 ||
            !std::isfinite(keplerConstant) || keplerConstant <= 0.0 ||
            !std::isfinite(inclination) || !std::isfinite(ascendingNode) ||
            !std::isfinite(periapsis) || !std::isfinite(meanAnomaly))
            throw std::invalid_argument("Invalid elliptic orbit parameters");
    }

    double period() const {
        return std::sqrt(keplerConstant * semiMajorAxis * semiMajorAxis * semiMajorAxis);
    }

    static double wrap(double angle) {
        return std::remainder(angle, 2.0 * std::numbers::pi);
    }

    double eccentricAnomaly() const {
        const double mean = wrap(meanAnomaly);
        double lower = -std::numbers::pi;
        double upper = std::numbers::pi;
        double estimate = eccentricity < 0.8 ? mean : std::copysign(std::numbers::pi, mean);
        for (int iteration = 0; iteration < 80; ++iteration) {
            const double residual = estimate - eccentricity * std::sin(estimate) - mean;
            if (std::abs(residual) < 1e-13) break;
            if (residual > 0.0) upper = estimate;
            else lower = estimate;
            const double next = estimate - residual / (1.0 - eccentricity * std::cos(estimate));
            estimate = next > lower && next < upper ? next : (lower + upper) * 0.5;
        }
        return estimate;
    }

    Point position() const {
        const double anomaly = eccentricAnomaly();
        const double localX = semiMajorAxis * (std::cos(anomaly) - eccentricity);
        const double localY = semiMajorAxis * std::sqrt(1.0 - eccentricity * eccentricity) * std::sin(anomaly);
        const double rotatedX = localX * std::cos(periapsis) - localY * std::sin(periapsis);
        const double rotatedY = localX * std::sin(periapsis) + localY * std::cos(periapsis);
        return Point(rotatedX * std::cos(ascendingNode) - rotatedY * std::cos(inclination) * std::sin(ascendingNode),
                     rotatedX * std::sin(ascendingNode) + rotatedY * std::cos(inclination) * std::cos(ascendingNode),
                     rotatedY * std::sin(inclination));
    }

    void advance(double seconds) {
        meanAnomaly = wrap(meanAnomaly + 2.0 * std::numbers::pi * seconds / period());
    }
};
