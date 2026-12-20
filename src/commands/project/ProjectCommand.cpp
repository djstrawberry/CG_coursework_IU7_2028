#include "ProjectCommand.h"
#include "../../managers/ManagerProvider.h"

void SaveProjectCommand::execute() { ManagerProvider::getProjectManager()->save(m_path, m_settings); }
void LoadProjectCommand::execute() { m_settings = ManagerProvider::getProjectManager()->load(m_path); }
