#include "DefaultConvertCoordinatesStrategy.h"

void DefaultConvertCoordinatesStrategy::convertPoint(std::vector<Point> &points, const size_t width,
                                                    const size_t height)
{
    double centerX = width / 2.0;
    double centerY = height / 2.0;

    for (auto &point : points)
    {
        point.setX(point.getX() * centerX + centerX);
        point.setY(-point.getY() * centerY + centerY);
    }
}
