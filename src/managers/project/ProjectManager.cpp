#include "ProjectManager.h"
#include "../ManagerProvider.h"
#include "../scene/SceneManager.h"
#include "../camera/CameraManager.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <cmath>
#include <set>

namespace {
void fail(const QString& message) { throw std::runtime_error(message.toStdString()); }
double number(const QJsonObject& object, const QString& key) {
    const auto value = object.value(key);
    if (!value.isDouble() || !std::isfinite(value.toDouble())) fail("Некорректное числовое поле: " + key);
    return value.toDouble();
}
size_t identifier(const QJsonValue& value) {
    bool valid = false;
    const auto parsed = value.toString().toULongLong(&valid);
    if (!value.isString() || !valid || parsed >= std::numeric_limits<size_t>::max() - 1) fail("Некорректный идентификатор");
    return static_cast<size_t>(parsed);
}
QJsonValue identifier(size_t value) { return QString::number(static_cast<qulonglong>(value)); }
bool boolean(const QJsonObject& object, const QString& key) {
    if (!object.value(key).isBool()) fail("Некорректное логическое поле: " + key);
    return object.value(key).toBool();
}
QJsonObject objectValue(const QJsonObject& object, const QString& key) {
    if (!object.value(key).isObject()) fail("Отсутствует раздел: " + key);
    return object.value(key).toObject();
}
QJsonArray arrayValue(const QJsonObject& object, const QString& key) {
    if (!object.value(key).isArray()) fail("Отсутствует список: " + key);
    return object.value(key).toArray();
}
QJsonArray point(const Point& value) { return {value.getX(), value.getY(), value.getZ()}; }
Point point(const QJsonValue& value) {
    const auto array = value.toArray();
    if (!value.isArray() || array.size() != 3) fail("Некорректные координаты");
    for (const auto& coordinate : array)
        if (!coordinate.isDouble() || !std::isfinite(coordinate.toDouble())) fail("Некорректные координаты");
    return Point(array[0].toDouble(), array[1].toDouble(), array[2].toDouble());
}
size_t resolution(const QJsonObject& object, const QString& key, int maximum) {
    const double value = number(object, key);
    if (value < 0 || value > maximum || value != std::floor(value)) fail("Некорректная детализация: " + key);
    return static_cast<size_t>(value);
}
}

void ProjectManager::save(const QString& path, const ProjectSettings& settings) const {
    ManagerProvider::getCameraManager()->updateTracking();
    const auto scene = ManagerProvider::getSceneManager()->captureState();
    const auto cameras = ManagerProvider::getCameraManager()->captureState();
    QJsonArray bodies;
    for (const auto& saved : scene.bodies) {
        const auto& parameters = saved.parameters;
        const auto& orbit = parameters.orbit;
        const auto& material = parameters.material;
        QJsonObject body{{"id", identifier(saved.id)}, {"parent", identifier(saved.parent)},
            {"name", QString::fromStdString(saved.name)}, {"radius", parameters.radius},
            {"geometry", parameters.geometryType}, {"slices", int(parameters.slices)},
            {"stacks", int(parameters.stacks)}, {"subdivisions", int(parameters.subdivisions)},
            {"spinAngle", parameters.spinAngle}, {"spinSpeed", parameters.spinSpeed}, {"axialTilt", parameters.axialTilt},
            {"orbit", QJsonObject{{"a", orbit.semiMajorAxis}, {"e", orbit.eccentricity},
                {"inclination", orbit.inclination}, {"ascendingNode", orbit.ascendingNode},
                {"periapsis", orbit.periapsis}, {"meanAnomaly", orbit.meanAnomaly}}},
            {"material", QJsonObject{{"r", material.r()}, {"g", material.g()}, {"b", material.b()},
                {"ambient", material.ambient()}, {"diffuse", material.diffuse()}, {"specular", material.specular()},
                {"shininess", material.shininess()}, {"surfaceType", material.surfaceType()}}}};
        bodies.append(body);
    }
    QJsonArray cameraArray;
    for (const auto& camera : cameras.cameras)
        cameraArray.append(QJsonObject{{"id", identifier(camera.id)}, {"position", point(camera.position)},
            {"target", point(camera.target)}, {"fov", camera.fov},
            {"trackedBody", camera.trackedBody ? identifier(*camera.trackedBody) : QJsonValue(QJsonValue::Null)}});
    QJsonArray light;
    for (float channel : scene.lightColor) light.append(channel);
    const QJsonObject document{{"format", "PlanetSystemDesigner"}, {"version", 1},
        {"keplerConstant", scene.keplerConstant}, {"light", light}, {"bodies", bodies},
        {"cameras", cameraArray}, {"activeCamera", identifier(cameras.activeId)},
        {"settings", QJsonObject{{"simulationTime", settings.simulationTime}, {"timeScale", settings.timeScale},
            {"paused", settings.paused}, {"showOrbits", settings.showOrbits},
            {"selectedBody", settings.selectedBody == std::numeric_limits<size_t>::max()
                ? QJsonValue(QJsonValue::Null) : identifier(settings.selectedBody)}}}};
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) fail("Не удалось открыть файл для сохранения: " + file.errorString());
    const auto data = QJsonDocument(document).toJson(QJsonDocument::Indented);
    if (file.write(data) != data.size() || !file.commit()) fail("Не удалось сохранить систему: " + file.errorString());
}

ProjectSettings ProjectManager::load(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) fail("Не удалось открыть систему: " + file.errorString());
    if (file.size() > 10 * 1024 * 1024) fail("Файл системы слишком большой");
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) fail("Повреждён JSON: " + parseError.errorString());
    const auto root = document.object();
    if (root.value("format").toString() != "PlanetSystemDesigner" || number(root, "version") != 1)
        fail("Неизвестный формат или версия системы");
    SceneState scene;
    scene.keplerConstant = number(root, "keplerConstant");
    scene.lightColor.clear();
    for (const auto& channel : arrayValue(root, "light")) {
        if (!channel.isDouble()) fail("Некорректный цвет света");
        scene.lightColor.push_back(channel.toDouble());
    }
    std::set<size_t> bodyIds;
    for (const auto& value : arrayValue(root, "bodies")) {
        if (!value.isObject()) fail("Некорректное описание тела");
        const auto body = value.toObject();
        BodyParameters parameters;
        parameters.radius = number(body, "radius");
        parameters.geometryType = int(resolution(body, "geometry", 1));
        parameters.slices = resolution(body, "slices", 128);
        parameters.stacks = resolution(body, "stacks", 128);
        parameters.subdivisions = resolution(body, "subdivisions", 4);
        parameters.spinAngle = number(body, "spinAngle");
        parameters.spinSpeed = number(body, "spinSpeed");
        parameters.axialTilt = number(body, "axialTilt");
        const auto orbit = objectValue(body, "orbit");
        parameters.orbit = {number(orbit, "a"), number(orbit, "e"), number(orbit, "inclination"),
            number(orbit, "ascendingNode"), number(orbit, "periapsis"), number(orbit, "meanAnomaly"), scene.keplerConstant};
        const auto material = objectValue(body, "material");
        parameters.material = Material(number(material, "r"), number(material, "g"), number(material, "b"),
            number(material, "ambient"), number(material, "diffuse"), number(material, "specular"), number(material, "shininess"));
        parameters.material.setSurfaceType(int(resolution(material, "surfaceType", 2)));
        const size_t id = identifier(body.value("id"));
        if (!body.value("name").isString() || !bodyIds.insert(id).second) fail("Некорректное имя или повторяющийся идентификатор тела");
        scene.bodies.push_back({id, identifier(body.value("parent")), body.value("name").toString().toStdString(), parameters});
    }
    CameraState cameraState;
    cameraState.activeId = identifier(root.value("activeCamera"));
    for (const auto& value : arrayValue(root, "cameras")) {
        if (!value.isObject()) fail("Некорректное описание камеры");
        const auto camera = value.toObject();
        std::optional<size_t> tracked;
        if (!camera.contains("trackedBody")) fail("Не заданы параметры слежения камеры");
        if (!camera.value("trackedBody").isNull()) {
            tracked = identifier(camera.value("trackedBody"));
            if (!bodyIds.contains(*tracked)) fail("Отсутствует тело слежения камеры");
        }
        cameraState.cameras.push_back({identifier(camera.value("id")), point(camera.value("position")),
            point(camera.value("target")), number(camera, "fov"), tracked});
    }
    const auto ui = objectValue(root, "settings");
    ProjectSettings settings;
    settings.simulationTime = number(ui, "simulationTime");
    settings.timeScale = number(ui, "timeScale");
    settings.paused = boolean(ui, "paused");
    settings.showOrbits = boolean(ui, "showOrbits");
    if (!ui.contains("selectedBody")) fail("Не задано выбранное тело");
    if (!ui.value("selectedBody").isNull()) {
        settings.selectedBody = identifier(ui.value("selectedBody"));
        if (!bodyIds.contains(settings.selectedBody)) fail("Отсутствует выбранное тело");
    }
    if (settings.simulationTime < 0 || settings.timeScale < 0.01 || settings.timeScale > 100)
        fail("Некорректное время модели");
    CameraManager preparedCameras;
    preparedCameras.restoreState(cameraState);
    ManagerProvider::getSceneManager()->restoreState(scene);
    ManagerProvider::getCameraManager()->swapState(preparedCameras);
    ManagerProvider::getSceneManager()->selectBody(settings.selectedBody);
    return settings;
}
