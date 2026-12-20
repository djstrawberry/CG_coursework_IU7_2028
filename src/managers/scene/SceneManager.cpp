#include "SceneManager.h"
#include "../../visitors/params/SetParamsVisitor.h"
#include "../../visitors/animation/AnimationVisitor.h"
#include "../../component/primitive/invisible/light/default/DefaultLight.h"
#include "../../component/primitive/invisible/light/BaseLight.h"
#include "../../component/primitive/visible/model/celestial/CelestialBody.h"
#include <functional>
#include <set>

SceneManager::SceneManager() : m_scene(Scene::getInstance()) {}

void SceneManager::setSphereFactory(std::shared_ptr<SphereFactory> factory) {
    m_sphereFactory = std::move(factory);
}

size_t SceneManager::addObject(const std::shared_ptr<BaseObject>& obj) {
    return m_scene.addObject(obj);
}

void SceneManager::removeObject(size_t id) {
    if (id == 0) return;
    if (m_selectedId == id) m_selectedId = std::numeric_limits<size_t>::max();
    std::vector<size_t> children;
    for (const auto& [child, parent] : m_parents)
        if (parent == id) children.push_back(child);
    for (size_t child : children) removeObject(child);
    if (m_parents.contains(id)) {
        m_systems.at(m_parents.at(id))->remove(id);
        m_parents.erase(id);
    }
    m_systems.erase(id);
    m_names.erase(id);
    m_scene.removeObject(id);
}

std::shared_ptr<BaseObject> SceneManager::getObject(size_t id) {
    auto it = m_scene.getObject(id);
    if (it != m_scene.end()) {
        return it->second; 
    }
    return nullptr;
}

void SceneManager::setObjectName(size_t id, const std::string& name) {
    m_names[id] = name;
}

std::string SceneManager::getObjectName(size_t id) const {
    auto it = m_names.find(id);
    return it != m_names.end() ? it->second : "Unnamed";
}

void SceneManager::setOrbitCenter(size_t id, const Point &orbitCenter)
{
    auto obj = getObject(id);
    if (!obj) return;
    if (id != 0 && orbitCenter != getObject(getParent(id))->getCenter())
        throw std::invalid_argument("Центр орбиты определяется родительским телом");
    auto visitor = std::make_shared<SetParamsVisitor>(orbitCenter);
    obj->accept(visitor);
}

size_t SceneManager::addCelestialBody(const std::string &name, double radius, const Point &center, const Material &material)
{
    auto sphereImpl = m_sphereFactory->createSphere(radius, center);
    auto body = std::make_shared<CelestialBody>(sphereImpl); 
    auto initVisitor = std::make_shared<SetParamsVisitor>(material, center);
    body->accept(initVisitor);
    size_t id = addObject(body);
    auto system = std::make_shared<Composite>();
    system->addWithId(id, body);
    m_systems[id] = system;
    setObjectName(id, name);
    return id;
}

size_t SceneManager::addPlanet(const std::string &name, double radius, const Point &orbitCenter,
                                double orbitRadius, double orbitAngle, double orbitSpeed, const Material &material)
{
    if (!getObject(0) || orbitCenter != getObject(0)->getCenter())
        throw std::invalid_argument("Для создания планеты нужен центр орбиты в звезде");
    OrbitParameters requested;
    requested.semiMajorAxis = orbitRadius;
    requested.keplerConstant = m_keplerConstant;
    requested.validate();
    if (orbitSpeed != 0.0 && std::abs(orbitSpeed - 360.0 / requested.period()) > 1e-8)
        throw std::invalid_argument("Скорость обращения определяется законом Кеплера");
    size_t id = addCelestialBody(name, radius, Point{}, material);
    BodyParameters parameters;
    parameters.radius = radius;
    parameters.material = material;
    parameters.orbit.semiMajorAxis = orbitRadius;
    parameters.orbit.meanAnomaly = orbitAngle * std::numbers::pi / 180.0;
    configureBody(id, parameters, 0);
    return id;
}

void SceneManager::updateCelestialBody(size_t id, double radius, const Point& center, const Material& material)
{
    auto obj = getObject(id);
    if (!obj) return;
    auto visitor = std::make_shared<SetParamsVisitor>(radius, center, material);
    obj->accept(visitor);
}

void SceneManager::advanceOrbits(double deltaSeconds)
{
    if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0) return;
    if (m_systems.contains(0)) advanceSystem(0, deltaSeconds, Point{});
}

void SceneManager::advanceSystem(size_t id, double seconds, const Point& focus) {
    auto body = getObject(id);
    if (!body) return;
    body->accept(std::make_shared<AnimationVisitor>(seconds, focus));
    const Point center = body->getCenter();
    for (const auto& [child, parent] : m_parents)
        if (parent == id) advanceSystem(child, seconds, center);
}

BodyParameters SceneManager::getBodyParameters(size_t id) const {
    auto found = m_scene.getObjects().find(id);
    if (found == m_scene.getObjects().end() || !m_systems.contains(id))
        throw std::invalid_argument("Celestial body not found");
    BodyParameters parameters;
    found->second->accept(std::make_shared<BodyStateVisitor>(parameters));
    return parameters;
}

size_t SceneManager::getParent(size_t id) const {
    auto found = m_parents.find(id);
    return found == m_parents.end() ? 0 : found->second;
}

bool SceneManager::isDescendant(size_t id, size_t ancestor) const {
    while (m_parents.contains(id)) {
        id = m_parents.at(id);
        if (id == ancestor) return true;
    }
    return false;
}

void SceneManager::configureBody(size_t id, const BodyParameters& parameters, size_t parentId) {
    parameters.orbit.validate();
    if (parameters.geometryType == 0 &&
        (parameters.slices < 3 || parameters.slices > 128 || parameters.stacks < 2 || parameters.stacks > 128))
        throw std::invalid_argument("Некорректная детализация UV-сферы");
    if (!std::isfinite(parameters.radius) || parameters.radius <= 0.0 ||
        !std::isfinite(parameters.spinSpeed) || !std::isfinite(parameters.axialTilt))
        throw std::invalid_argument("Invalid body parameters");
    if (!m_systems.contains(id) || !m_systems.contains(parentId) ||
        (id != 0 && (id == parentId || isDescendant(parentId, id))))
        throw std::invalid_argument("Invalid parent: hierarchy must not contain cycles");
    auto adjusted = parameters;
    adjusted.orbitEnabled = id != 0;
    adjusted.material.setIsStar(id == 0);
    adjusted.orbit.keplerConstant = m_keplerConstant;
    if (id != 0) {
        if (m_parents.contains(id)) m_systems.at(m_parents.at(id))->remove(id);
        m_parents[id] = parentId;
        m_systems.at(parentId)->addWithId(id, m_systems.at(id));
    }
    getObject(id)->accept(std::make_shared<BodyStateVisitor>(adjusted, getObject(parentId)->getCenter()));
    advanceOrbits(0.0);
}

void SceneManager::setKeplerConstant(double value) {
    if (!std::isfinite(value) || value <= 0.0) throw std::invalid_argument("Invalid Kepler constant");
    m_keplerConstant = value;
    for (const auto& [id, system] : m_systems) {
        auto parameters = getBodyParameters(id);
        parameters.orbit.keplerConstant = value;
        getObject(id)->accept(std::make_shared<BodyStateVisitor>(parameters, getObject(getParent(id))->getCenter()));
    }
    advanceOrbits(0.0);
}

void SceneManager::setCelestialMaterial(size_t id, const Material &mat)
{
    auto obj = getObject(id);
    if (!obj) return;
    auto visitor = std::make_shared<SetParamsVisitor>(mat);
    obj->accept(visitor);
}

void SceneManager::transformCelestial(size_t id, double orbitRadius, double orbitSpeed)
{
    auto parameters = getBodyParameters(id);
    parameters.orbit.semiMajorAxis = orbitRadius;
    parameters.orbit.validate();
    if (orbitSpeed != 0.0 && std::abs(orbitSpeed - 360.0 / parameters.orbit.period()) > 1e-8)
        throw std::invalid_argument("Скорость определяется законом Кеплера; измените размер орбиты или общий коэффициент");
    configureBody(id, parameters, getParent(id));
}

void SceneManager::selectBody(size_t id) {
    if (m_systems.contains(m_selectedId))
        getObject(m_selectedId)->accept(std::make_shared<BodyStateVisitor>(false));
    m_selectedId = m_systems.contains(id) ? id : std::numeric_limits<size_t>::max();
    if (m_systems.contains(m_selectedId))
        getObject(m_selectedId)->accept(std::make_shared<BodyStateVisitor>(true));
}

size_t SceneManager::pickBody(const Point& origin, const Point& direction) const {
    const Point ray = direction.normalized();
    double nearest = std::numeric_limits<double>::infinity();
    size_t picked = std::numeric_limits<size_t>::max();
    for (const auto& [id, system] : m_systems) {
        const Point offset = origin - m_scene.getObjects().at(id)->getCenter();
        const double radius = getBodyParameters(id).radius;
        const double along = offset.dot(ray);
        const double discriminant = along * along - offset.dot(offset) + radius * radius;
        if (discriminant < 0.0) continue;
        double distance = -along - std::sqrt(discriminant);
        if (distance < 0.1) distance = -along + std::sqrt(discriminant);
        if (distance >= 0.1 && distance < nearest) { nearest = distance; picked = id; }
    }
    return picked;
}

double SceneManager::getSystemRadius() const {
    double radius = 1.0;
    for (const auto& [id, system] : m_systems) {
        double extent = getBodyParameters(id).radius;
        size_t ancestor = id;
        while (ancestor != 0) {
            const auto orbit = getBodyParameters(ancestor).orbit;
            extent += orbit.semiMajorAxis * (1.0 + orbit.eccentricity);
            ancestor = getParent(ancestor);
        }
        radius = std::max(radius, extent);
    }
    return radius;
}

SceneState SceneManager::captureState() const {
    SceneState state;
    state.keplerConstant = m_keplerConstant;
    if (auto light = getLightSource()) state.lightColor = light->getColor();
    for (const auto& [id, system] : m_systems)
        state.bodies.push_back({id, getParent(id), getObjectName(id), getBodyParameters(id)});
    return state;
}

void SceneManager::restoreState(const SceneState& state) {
    if (state.bodies.empty() || state.bodies.size() > 256 || !std::isfinite(state.keplerConstant) || state.keplerConstant <= 0)
        throw std::invalid_argument("Некорректный состав системы или коэффициент Кеплера");
    if (state.lightColor.size() != 4) throw std::invalid_argument("Некорректный цвет света");
    for (size_t index = 0; index < 4; ++index)
        if (!std::isfinite(state.lightColor[index]) || state.lightColor[index] < 0 || state.lightColor[index] > (index == 3 ? 5 : 1))
            throw std::invalid_argument("Некорректные параметры света");
    std::map<size_t, SavedBody> records;
    std::map<size_t, std::shared_ptr<Composite>> systems;
    std::map<size_t, size_t> parents;
    std::map<size_t, std::string> names;
    Scene::objectMap objects;
    size_t nextId = 0;
    for (const auto& record : state.bodies) {
        auto parameters = record.parameters;
        parameters.orbit.keplerConstant = state.keplerConstant;
        parameters.orbit.validate();
        if (record.id >= std::numeric_limits<size_t>::max() - 1 || !records.emplace(record.id, record).second ||
            !std::isfinite(parameters.radius) || parameters.radius <= 0 || parameters.radius > 1000000 ||
            parameters.orbit.semiMajorAxis > 1000000 || record.name.empty() || record.name.size() > 1024 ||
            parameters.geometryType < 0 || parameters.geometryType > 1 ||
            (parameters.geometryType == 0 && (parameters.slices < 3 || parameters.slices > 128 || parameters.stacks < 2 || parameters.stacks > 128)) ||
            (parameters.geometryType == 1 && parameters.subdivisions > 4))
            throw std::invalid_argument("Некорректные параметры небесного тела");
        const auto material = parameters.material;
        for (float value : {material.r(), material.g(), material.b(), material.ambient(), material.diffuse(), material.specular()})
            if (!std::isfinite(value) || value < 0 || value > 1) throw std::invalid_argument("Некорректный материал");
        if (!std::isfinite(material.shininess()) || material.shininess() < 1 || material.shininess() > 256 ||
            material.surfaceType() < 0 || material.surfaceType() > 2)
            throw std::invalid_argument("Некорректный материал");
        parameters.orbitEnabled = record.id != 0;
        parameters.material.setIsStar(record.id == 0);
        std::shared_ptr<SphereImpl> implementation;
        if (parameters.geometryType == 0)
            implementation = std::make_shared<ParametricSphereImpl>(parameters.radius, Point{}, parameters.slices, parameters.stacks);
        else
            implementation = std::make_shared<TessellatedSphereImpl>(parameters.radius, Point{}, parameters.subdivisions);
        auto body = std::make_shared<CelestialBody>(implementation);
        body->accept(std::make_shared<BodyStateVisitor>(parameters, Point{}));
        objects[record.id] = body;
        systems[record.id] = std::make_shared<Composite>();
        systems.at(record.id)->addWithId(record.id, body);
        names[record.id] = record.name;
        nextId = std::max(nextId, record.id + 1);
    }
    if (!records.contains(0) || records.at(0).parent != 0) throw std::invalid_argument("В системе должна быть центральная звезда");
    for (const auto& [id, record] : records) {
        if (id == 0) continue;
        std::set<size_t> visited{id};
        size_t ancestor = record.parent;
        while (ancestor != 0) {
            if (!records.contains(ancestor) || !visited.insert(ancestor).second)
                throw std::invalid_argument("Цикл или отсутствующее родительское тело");
            ancestor = records.at(ancestor).parent;
        }
        if (!records.contains(record.parent)) throw std::invalid_argument("Отсутствует родительское тело");
        parents[id] = record.parent;
        systems.at(record.parent)->addWithId(id, systems.at(id));
    }
    std::function<void(size_t, const Point&)> positionSystem = [&](size_t id, const Point& focus) {
        auto parameters = records.at(id).parameters;
        parameters.orbit.keplerConstant = state.keplerConstant;
        parameters.orbitEnabled = id != 0;
        parameters.material.setIsStar(id == 0);
        objects.at(id)->accept(std::make_shared<BodyStateVisitor>(parameters, focus));
        for (const auto& [child, parent] : parents)
            if (parent == id) positionSystem(child, objects.at(id)->getCenter());
    };
    positionSystem(0, Point{});
    objects[nextId] = std::make_shared<DefaultLight>(std::make_shared<LightImpl>(Point{}, state.lightColor));
    m_scene.replaceObjects(std::move(objects), nextId + 1);
    m_systems.swap(systems);
    m_parents.swap(parents);
    m_names.swap(names);
    m_keplerConstant = state.keplerConstant;
    m_selectedId = std::numeric_limits<size_t>::max();
}

void SceneManager::addLightSource(std::shared_ptr<BaseLight> light)
{
    for (auto& [id, obj] : m_scene.getObjects()) {
        if (std::dynamic_pointer_cast<BaseLight>(obj)) {
            m_scene.removeObject(id);
            break;
        }
    }
    m_scene.addObject(light);
}

std::shared_ptr<BaseLight> SceneManager::getLightSource() const
{
    for (const auto& [id, obj] : m_scene.getObjects()) {
        auto light = std::dynamic_pointer_cast<BaseLight>(obj);
        if (light) return light;
    }
    return nullptr;
}

void SceneManager::addLight(const Point& pos, const std::vector<float>& color)
{
    auto impl = std::make_shared<LightImpl>(pos, color);
    auto light = std::make_shared<DefaultLight>(impl);
    addLightSource(light);
}

void SceneManager::updateLight(const Point& pos, const std::vector<float>& color)
{
    auto light = getLightSource();
    if (light) {
        light->setPosition(pos);
        light->setColor(color);
    }
}

void SceneManager::accept(std::shared_ptr<BaseVisitor> visitor) {
    if (m_systems.contains(0)) m_systems.at(0)->accept(visitor);
    for (auto& [id, obj] : m_scene.getObjects()) {
        if (obj && !obj->isVisible()) {
            obj->accept(visitor);
        }
    }
}

const std::map<size_t, std::shared_ptr<BaseObject>>& SceneManager::getObjects() const {
    return m_scene.getObjects();
}
