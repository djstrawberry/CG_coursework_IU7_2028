#pragma once

#include <QString>
#include <limits>

struct ProjectSettings {
    double simulationTime = 0.0;
    double timeScale = 1.0;
    bool paused = false;
    bool showOrbits = true;
    size_t selectedBody = std::numeric_limits<size_t>::max();
};

class ProjectManager {
public:
    void save(const QString& path, const ProjectSettings& settings) const;
    ProjectSettings load(const QString& path);
};
