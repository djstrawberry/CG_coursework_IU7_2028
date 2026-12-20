#pragma once

#include "../BaseCommand.h"
#include "../../point/Point.h"
#include "../../managers/camera/CameraManager.h"
#include <memory>
#include <optional>

class CameraManager;

class RestoreCameraStateCommand : public BaseCommand {
    CameraState m_state;
public:
    explicit RestoreCameraStateCommand(const CameraState& state) : m_state(state) {}
    void execute() override;
};

class FitSystemCommand : public BaseCommand {
public:
    void execute() override;
};

class TrackBodyCommand : public BaseCommand {
    std::optional<size_t> m_id;
public:
    explicit TrackBodyCommand(std::optional<size_t> id) : m_id(id) {}
    void execute() override;
};

class UpdateTrackingCommand : public BaseCommand {
public:
    void execute() override;
};

class AddCameraCommand : public BaseCommand {
    Point m_position;
    Point m_target;
    double m_fov;
    size_t m_id = 0;
public:
    AddCameraCommand(const Point& position, const Point& target, double fov)
        : m_position(position), m_target(target), m_fov(fov) {}
    void execute() override;
    size_t getAssignedId() const { return m_id; }
};

class ActivateCameraCommand : public BaseCommand {
    size_t m_id;
public:
    explicit ActivateCameraCommand(size_t id) : m_id(id) {}
    void execute() override;
};

class MoveActiveCameraCommand : public BaseCommand
{
private:
    using Action = void (CameraManager::*)(const Point &);

    Action m_action;
    Point m_disp;

    std::shared_ptr<CameraManager> m_camManager;

public:
    MoveActiveCameraCommand(const Point &displacement);
    ~MoveActiveCameraCommand() override = default;

    void execute() override;
};

class SetActiveCameraDetailsCommand : public BaseCommand
{
private:
    using Action = void (CameraManager::*)(const Point &, const Point &, double);

    Action m_action;
    Point m_pos;
    Point m_target;
    double m_fov;

    std::shared_ptr<CameraManager> m_camManager;

public:
    SetActiveCameraDetailsCommand(const Point &pos, const Point &target, double fov);
    ~SetActiveCameraDetailsCommand() override = default;

    void execute() override;
};
