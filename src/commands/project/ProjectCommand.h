#pragma once

#include "../BaseCommand.h"
#include "../../managers/project/ProjectManager.h"

class SaveProjectCommand : public BaseCommand {
    QString m_path;
    ProjectSettings m_settings;
public:
    SaveProjectCommand(const QString& path, const ProjectSettings& settings) : m_path(path), m_settings(settings) {}
    void execute() override;
};

class LoadProjectCommand : public BaseCommand {
    QString m_path;
    ProjectSettings m_settings;
public:
    explicit LoadProjectCommand(const QString& path) : m_path(path) {}
    void execute() override;
    ProjectSettings getSettings() const { return m_settings; }
};
