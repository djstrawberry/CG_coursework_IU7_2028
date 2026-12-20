#pragma once

#include "../../component/primitive/invisible/camera/BaseCamera.h"
#include "../../point/Point.h"
#include <map>
#include <memory>
#include <optional>
#include <vector>

struct SavedCamera {
    size_t id;
    Point position;
    Point target;
    double fov;
    std::optional<size_t> trackedBody;
};

struct CameraState {
    std::vector<SavedCamera> cameras;
    size_t activeId = 0;
};

class CameraManager {
public:
    CameraManager() = default;
    ~CameraManager() = default;

    size_t addCamera(const std::shared_ptr<BaseCamera>& camera);
    void setActiveCamera(size_t id);
    std::shared_ptr<BaseCamera> getActiveCamera() const;
    void moveActiveCamera(const Point &displacement);
    void setActiveCameraDetails(const Point &pos, const Point &target, double fov);
    size_t getActiveCameraId() const { return m_activeCameraId; }
    const auto& getCameras() const { return m_cameras; }
    void trackBody(std::optional<size_t> id);
    std::optional<size_t> getTrackedBody() const;
    void updateTracking();
    void fitSystem();
    CameraState captureState() const;
    void restoreState(const CameraState& state);
    void swapState(CameraManager& other) noexcept;

private:
    std::map<size_t, std::shared_ptr<BaseCamera>> m_cameras;
    size_t m_activeCameraId = 0;
    size_t m_cameraCounter = 0;
    std::map<size_t, size_t> m_tracking;
};
