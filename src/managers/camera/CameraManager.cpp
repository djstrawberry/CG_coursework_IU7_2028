#include "CameraManager.h"
#include "../ManagerProvider.h"
#include "../scene/SceneManager.h"
#include "../../component/primitive/invisible/camera/default/DefaultCamera.h"
#include "../../component/primitive/invisible/camera/CameraAdapter.h"
#include <cmath>
#include <numbers>
#include <limits>

size_t CameraManager::addCamera(const std::shared_ptr<BaseCamera>& camera) {
    size_t id = m_cameraCounter++;
    m_cameras[id] = camera;
    if (m_cameras.size() == 1) {
        m_activeCameraId = id;
    }
    return id;
}

void CameraManager::setActiveCamera(size_t id) {
    if (m_cameras.find(id) != m_cameras.end()) {
        m_activeCameraId = id;
    }
}

std::shared_ptr<BaseCamera> CameraManager::getActiveCamera() const {
    auto it = m_cameras.find(m_activeCameraId);
    if (it != m_cameras.end()) {
        return it->second;
    }
    return nullptr;
}

void CameraManager::moveActiveCamera(const Point &displacement)
{
    auto activeCamera = getActiveCamera();
    if (activeCamera) {
        Point oldPos = activeCamera->getPosition();
        activeCamera->setPosition(oldPos + displacement);
    }
}

void CameraManager::setActiveCameraDetails(const Point &pos, const Point &target, double fov)
{
    auto activeCamera = getActiveCamera();
    if (activeCamera) {
        activeCamera->setPosition(pos);
        activeCamera->setTarget(target);
        activeCamera->setFov(fov);
    }
}

void CameraManager::trackBody(std::optional<size_t> id) {
    if (!id) { m_tracking.erase(m_activeCameraId); return; }
    auto body = ManagerProvider::getSceneManager()->getObject(*id);
    if (!body || !body->isVisible()) throw std::invalid_argument("Выберите небесное тело для слежения");
    m_tracking[m_activeCameraId] = *id;
    updateTracking();
}

std::optional<size_t> CameraManager::getTrackedBody() const {
    auto found = m_tracking.find(m_activeCameraId);
    return found == m_tracking.end() ? std::nullopt : std::optional<size_t>(found->second);
}

void CameraManager::updateTracking() {
    for (auto tracking = m_tracking.begin(); tracking != m_tracking.end();) {
        auto body = ManagerProvider::getSceneManager()->getObject(tracking->second);
        if (!body || !m_cameras.contains(tracking->first)) { tracking = m_tracking.erase(tracking); continue; }
        auto camera = m_cameras.at(tracking->first);
        const Point offset = body->getCenter() - camera->getTarget();
        camera->setPosition(camera->getPosition() + offset);
        camera->setTarget(body->getCenter());
        ++tracking;
    }
}

void CameraManager::fitSystem() {
    auto camera = getActiveCamera();
    if (!camera) return;
    trackBody(std::nullopt);
    Point direction = (camera->getPosition() - camera->getTarget()).normalized();
    if (direction.length() < 0.1) direction = Point(0, -1, 0.6).normalized();
    const double radius = ManagerProvider::getSceneManager()->getSystemRadius();
    const double distance = radius * 1.12 / std::sin(camera->getFov() * std::numbers::pi / 360.0);
    setActiveCameraDetails(direction * distance, Point{}, camera->getFov());
}

CameraState CameraManager::captureState() const {
    CameraState state;
    state.activeId = m_activeCameraId;
    for (const auto& [id, camera] : m_cameras) {
        std::optional<size_t> body;
        if (m_tracking.contains(id)) body = m_tracking.at(id);
        state.cameras.push_back({id, camera->getPosition(), camera->getTarget(), camera->getFov(), body});
    }
    return state;
}

void CameraManager::restoreState(const CameraState& state) {
    if (state.cameras.empty() || state.cameras.size() > 64) throw std::invalid_argument("Некорректный список камер");
    std::map<size_t, std::shared_ptr<BaseCamera>> cameras;
    std::map<size_t, size_t> tracking;
    size_t counter = 0;
    for (const auto& saved : state.cameras) {
        const auto validPoint = [](const Point& point) {
            return std::isfinite(point.getX()) && std::isfinite(point.getY()) && std::isfinite(point.getZ()) && point.length() < 1e9;
        };
        if (saved.id >= std::numeric_limits<size_t>::max() - 1 || cameras.contains(saved.id) ||
            !validPoint(saved.position) || !validPoint(saved.target) || (saved.position - saved.target).length() < 0.1 ||
            !std::isfinite(saved.fov) || saved.fov < 15 || saved.fov > 110)
            throw std::invalid_argument("Некорректные параметры камеры");
        auto implementation = std::make_shared<DefaultCameraImpl>();
        implementation->setPosition(saved.position);
        implementation->setTarget(saved.target);
        implementation->setFov(saved.fov);
        cameras[saved.id] = std::make_shared<CameraAdapter>(implementation);
        if (saved.trackedBody) tracking[saved.id] = *saved.trackedBody;
        counter = std::max(counter, saved.id + 1);
    }
    if (!cameras.contains(state.activeId)) throw std::invalid_argument("Отсутствует активная камера");
    m_cameras.swap(cameras);
    m_tracking.swap(tracking);
    m_cameraCounter = counter;
    m_activeCameraId = state.activeId;
}

void CameraManager::swapState(CameraManager& other) noexcept {
    m_cameras.swap(other.m_cameras);
    m_tracking.swap(other.m_tracking);
    std::swap(m_activeCameraId, other.m_activeCameraId);
    std::swap(m_cameraCounter, other.m_cameraCounter);
}
