#include "CameraCommand.h"
#include "../../managers/ManagerProvider.h"
#include "../../managers/camera/CameraManager.h"
#include "../../component/primitive/invisible/camera/default/DefaultCamera.h"
#include "../../component/primitive/invisible/camera/CameraAdapter.h"

void FitSystemCommand::execute() { ManagerProvider::getCameraManager()->fitSystem(); }
void RestoreCameraStateCommand::execute() { ManagerProvider::getCameraManager()->restoreState(m_state); }
void TrackBodyCommand::execute() { ManagerProvider::getCameraManager()->trackBody(m_id); }
void UpdateTrackingCommand::execute() { ManagerProvider::getCameraManager()->updateTracking(); }

void AddCameraCommand::execute() {
    auto implementation = std::make_shared<DefaultCameraImpl>();
    implementation->setPosition(m_position);
    implementation->setTarget(m_target);
    implementation->setFov(m_fov);
    m_id = ManagerProvider::getCameraManager()->addCamera(std::make_shared<CameraAdapter>(implementation));
}

void ActivateCameraCommand::execute() {
    auto manager = ManagerProvider::getCameraManager();
    manager->setActiveCamera(m_id);
}

MoveActiveCameraCommand::MoveActiveCameraCommand(const Point &displacement) :
    m_action(&CameraManager::moveActiveCamera), m_disp(displacement), m_camManager(ManagerProvider::getCameraManager())
{ }

void MoveActiveCameraCommand::execute()
{
    ((*m_camManager).*m_action)(m_disp);
}

SetActiveCameraDetailsCommand::SetActiveCameraDetailsCommand(const Point &pos, const Point &target, double fov) :
    m_action(&CameraManager::setActiveCameraDetails), m_pos(pos), m_target(target), m_fov(fov), m_camManager(ManagerProvider::getCameraManager())
{ }

void SetActiveCameraDetailsCommand::execute()
{
    ((*m_camManager).*m_action)(m_pos, m_target, m_fov);
}
