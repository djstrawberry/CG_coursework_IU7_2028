#include "component/primitive/visible/model/impl/Orbit.h"
#include "component/primitive/visible/model/impl/tessellated/TessellatedSphereImpl.h"
#include "component/primitive/visible/model/impl/parametric/ParametricSphereImpl.h"
#include "component/primitive/invisible/camera/default/DefaultCamera.h"
#include "factories/draw/qt/products/QtPainter.h"
#include "strategies/render/default/DefaultRenderStrategy.h"
#include "strategies/effects/SurpriseEffect.h"
#include "strategies/projection/default/DefaultProjectionStrategy.h"
#include "strategies/conversion/default/DefaultConvertCoordinatesStrategy.h"
#include "managers/ManagerProvider.h"
#include "managers/scene/SceneManager.h"
#include "managers/camera/CameraManager.h"
#include "managers/draw/DrawManager.h"
#include "commands/object/ObjectCommand.h"
#include "commands/camera/CameraCommand.h"
#include "commands/project/ProjectCommand.h"
#include "qt/inc/mainwindow.h"
#include <QApplication>
#include <QGraphicsPixmapItem>
#include <QElapsedTimer>
#include <QThread>
#include <QFile>
#include <QTemporaryDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QToolButton>
#include <iostream>
#include <stdexcept>

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
void close(double actual, double expected, double tolerance, const char* message) {
    require(std::abs(actual - expected) < tolerance, message);
}
void checkSurprise() {
    SurpriseEffect effect({{Point{}, 2.0, Qt::white}, {Point(10, 0, 0), 1.0, Qt::blue}},
                          {Point(0, -30, 30), Point{}, 60}, 15);
    close(effect.sceneOpacity(), 1, 1e-12, "Surprise starts with visible system");
    close((effect.camera().position - Point(0, -30, 30)).length(), 0, 1e-12, "Camera starts without jump");
    bool rejected = false;
    try { effect.advance(-1); } catch (const std::invalid_argument&) { rejected = true; }
    require(rejected, "Negative effect time rejected");
    auto frame = [&] {
        QImage result(640, 480, QImage::Format_RGB32);
        result.fill(Qt::black);
        QPainter painter(&result);
        effect.paint(painter, result.size());
        return result;
    };
    effect.advance(1.7);
    close(effect.sceneOpacity(), 0, 1e-12, "Explosion replaces system");
    const auto explosion = frame();
    bool visible = false;
    for (int row = 0; row < explosion.height(); ++row)
        for (int column = 0; column < explosion.width(); ++column)
            visible = visible || explosion.pixel(column, row) != qRgb(0, 0, 0);
    require(visible, "Explosion contains visible particles");
    effect.advance(1.5);
    const auto flash = frame();
    for (int row = 0; row < flash.height(); ++row)
        for (int column = 0; column < flash.width(); ++column)
            require(flash.pixel(column, row) == qRgb(255, 255, 255), "Flash covers whole viewport");
    effect.advance(10);
    require(effect.isFinished(), "Effect reaches terminal state");
    const auto empty = frame();
    for (int row = 0; row < empty.height(); ++row)
        for (int column = 0; column < empty.width(); ++column)
            require(empty.pixel(column, row) == qRgb(0, 0, 0), "Final space is empty black");
}
void checkOrbits() {
    OrbitParameters orbit;
    orbit.semiMajorAxis = 12;
    for (double eccentricity : {0.0, 0.2, 0.8, 0.95, 0.9999}) {
        orbit.eccentricity = eccentricity;
        for (int step = -100; step <= 100; ++step) {
            orbit.meanAnomaly = step * 0.1;
            const double anomaly = orbit.eccentricAnomaly();
            close(anomaly - eccentricity * std::sin(anomaly), OrbitParameters::wrap(orbit.meanAnomaly), 1e-11, "Kepler equation residual");
        }
        orbit.meanAnomaly = 0;
        close(orbit.position().length(), 12 * (1 - eccentricity), 1e-10, "Periapsis distance");
        orbit.meanAnomaly = std::numbers::pi;
        close(orbit.position().length(), 12 * (1 + eccentricity), 1e-10, "Apoapsis distance");
    }
    orbit.eccentricity = 0.6;
    const double period = orbit.period();
    orbit.semiMajorAxis *= 2;
    close(orbit.period() / period, std::sqrt(8.0), 1e-12, "Third Kepler law");
    double arealSpeed = 0;
    for (double mean : {0.1, 1.1, 2.1}) {
        orbit.meanAnomaly = mean;
        const Point position = orbit.position();
        orbit.advance(1e-5);
        const Point velocity = (orbit.position() - position) / 1e-5;
        const double measured = position.cross(velocity).length() / 2;
        if (arealSpeed != 0) close(measured, arealSpeed, 1e-4, "Equal areas in equal time");
        arealSpeed = measured;
    }
    orbit.meanAnomaly = 0;
    const Point start = orbit.position();
    orbit.advance(orbit.period());
    close((start - orbit.position()).length(), 0, 1e-10, "Full period return");
    orbit.meanAnomaly = 1;
    const double distance = orbit.position().length();
    orbit.inclination = 0.7;
    orbit.ascendingNode = 0.4;
    orbit.periapsis = 0.3;
    close(orbit.position().length(), distance, 1e-10, "Orbit rotations preserve distance");
    require(std::abs(orbit.position().getZ()) > 0.1, "Inclined orbit leaves reference plane");
    orbit.eccentricity = 1;
    bool rejected = false;
    try { orbit.validate(); } catch (const std::invalid_argument&) { rejected = true; }
    require(rejected, "Invalid ellipse rejected");
}

void checkGeometry() {
    ParametricSphereImpl sphere(3, Point(2, 4, 6), 24, 16);
    require(sphere.getVertices().size() == 425, "Parametric sphere vertex count");
    require(sphere.getEdges().size() == 768, "Parametric sphere edge count");
    for (const auto& vertex : sphere.getVertices())
        close((vertex.getPosition() - sphere.getCenter()).length(), 3, 1e-10, "Parametric sphere radius");
    OrbitParameters orbit;
    orbit.eccentricity = 0.4;
    sphere.setOrbit(orbit, true);
    sphere.advance(2.0, Point{});
    auto copy = sphere.clone();
    close(copy->getOrbit().eccentricity, 0.4, 1e-12, "Clone orbit");
    close(copy->getSpinAngle(), 0.7, 1e-12, "Clone rotation");
    sphere.setCenter(Point(-3, 2, 1));
    for (const auto& vertex : sphere.getVertices())
        close((vertex.getPosition() - sphere.getCenter()).length(), 3, 1e-10, "Moved sphere radius");
    sphere.setBaseCenter(Point(2, 3, 4));
    sphere.setOrbitRadius(8);
    sphere.setOrbitAngle(45);
    const Point expected = Point(2, 3, 4) + sphere.getOrbit().position();
    close((sphere.getCenter() - expected).length(), 0, 1e-12, "Legacy setters use Kepler orbit");
    sphere.advance(0, Point(2, 3, 4));
    close((sphere.getCenter() - expected).length(), 0, 1e-12, "Legacy edits survive next animation frame");
}

QImage render(const std::vector<std::shared_ptr<SphereImpl>>& spheres, const Point& cameraPosition, const Point& cameraTarget = Point{}) {
    auto scene = std::make_shared<QGraphicsScene>();
    scene->setSceneRect(0, 0, 256, 256);
    auto painter = std::make_shared<QtPainter>(scene);
    auto camera = std::make_shared<DefaultCameraImpl>();
    camera->setPosition(cameraPosition);
    camera->setTarget(cameraTarget);
    DefaultProjectionStrategy projection;
    DefaultConvertCoordinatesStrategy conversion;
    DefaultRenderStrategy renderer;
    renderer.beginScene();
    for (const auto& sphere : spheres) {
        std::vector<Point> projected;
        projection.project(*sphere, *camera, projected);
        conversion.convertPoint(projected, 256, 256);
        renderer.renderSphere(*sphere, projected, camera, 256, 256);
    }
    renderer.flushScene(painter);
    require(scene->items().size() == 1, "Single framebuffer output");
    return static_cast<QGraphicsPixmapItem*>(scene->items().first())->pixmap().toImage();
}

void checkRendering() {
    auto distant = std::make_shared<ParametricSphereImpl>(1, Point(10000000, 0, 0), 8, 4);
    const auto background = render({distant}, Point(0, -12, 0));
    const auto rotatedBackground = render({distant}, Point(12, 0, 0));
    const auto translatedBackground = render({distant}, Point(10, -12, 0), Point(10, 0, 0));
    require(background != rotatedBackground, "Starfield follows camera rotation");
    require(background == translatedBackground, "Distant starfield has no translation parallax");
    require(background == render({distant}, Point(0, -12, 0)), "Star directions remain stable between frames");
    auto sun = std::make_shared<ParametricSphereImpl>(2, Point{}, 44, 44);
    Material white(1, 1, 1);
    white.setIsStar(true);
    sun->setMaterial(white);
    const auto solarImage = render({sun}, Point(0, -12, 0));
    const QColor solarCenter(solarImage.pixel(128, 128));
    const QColor solarLimb(solarImage.pixel(160, 128));
    require(solarCenter.red() > 245 && solarCenter.red() == solarCenter.green() && solarCenter.green() == solarCenter.blue(),
            "Default solar surface is bright neutral white");
    require(solarLimb.red() < solarCenter.red(), "Solar surface darkens toward limb");
    white.setIsStar(false);
    sun->setMaterial(white);
    const auto withoutGlow = render({sun}, Point(0, -12, 0));
    require(qRed(solarImage.pixel(178, 128)) > qRed(withoutGlow.pixel(178, 128)), "Emissive surface adds soft halo outside disk");
    white.setIsStar(true);
    sun->setMaterial(white);
    auto occluder = std::make_shared<ParametricSphereImpl>(3, Point(0, -4, 0), 44, 44);
    occluder->setMaterial(Material(0.2f, 0.3f, 0.4f));
    require(render({sun, occluder}, Point(0, -12, 0)) == render({occluder}, Point(0, -12, 0)),
            "Fully occluded star does not generate halo through foreground body");
    require(solarImage.save("/tmp/cg-sun.png"), "Save solar rendering preview");
    auto front = std::make_shared<ParametricSphereImpl>(2, Point(0, -1, 0), 24, 16);
    auto back = std::make_shared<TessellatedSphereImpl>(3, Point(0, 2, 0), 2);
    Material red(1, 0, 0), blue(0, 0, 1);
    red.setIsStar(true);
    blue.setIsStar(true);
    front->setMaterial(red);
    back->setMaterial(blue);
    const auto first = render({front, back}, Point(0, -12, 0));
    const auto second = render({back, front}, Point(0, -12, 0));
    require(first == second, "Z-buffer is independent of draw order");
    const QColor center(first.pixel(128, 128));
    require(center.red() > 150 && center.blue() == 0, "Nearest surface wins depth test");
    front->setSelected(true);
    const auto selected = render({front, back}, Point(0, -12, 0));
    int highlighted = 0;
    for (int pixelY = 0; pixelY < selected.height(); ++pixelY)
        for (int pixelX = 0; pixelX < selected.width(); ++pixelX)
            if (selected.pixel(pixelX, pixelY) == 0xffffd166u) ++highlighted;
    require(highlighted > 20, "Selected visible surface has outline");
    const auto nearPlane = render({front}, Point(0, -3.01, 0));
    require(!nearPlane.isNull(), "Near-plane clipping produces valid framebuffer");
    const auto pole = render({front}, Point(0, 0, 12));
    require(!pole.isNull(), "Camera on polar axis renders");
}

template<class Widget> Widget* widget(MainWindow& window, const char* name) {
    auto* result = window.findChild<Widget*>(name);
    require(result != nullptr, name);
    return result;
}

void checkInterface(QApplication& application) {
    MainWindow window;
    window.resize(1280, 860);
    window.show();
    widget<QPushButton>(window, "pauseButton")->click();
    widget<QPushButton>(window, "demoButton")->click();
    application.processEvents();
    auto manager = ManagerProvider::getSceneManager();
    const auto initialStar = manager->getBodyParameters(0).material;
    close(initialStar.r(), 1, 1e-12, "Default star red channel");
    close(initialStar.g(), 1, 1e-12, "Default star green channel");
    close(initialStar.b(), 1, 1e-12, "Default star blue channel");
    auto* selector = widget<QComboBox>(window, "bodySelector");
    require(selector->count() == 7, "Demo creates star and five orbiting bodies");
    const size_t planet = selector->currentData().toULongLong();
    size_t moon = 0;
    for (const auto& [id, object] : manager->getObjects())
        if (id != 0 && object->isVisible() && manager->getParent(id) == planet) moon = id;
    require(moon != 0, "Nested satellite exists");
    require(manager->getSelectedBody() == planet, "Editor selection reaches scene");
    const double pausedAnomaly = manager->getBodyParameters(planet).orbit.meanAnomaly;
    QThread::msleep(25);
    application.processEvents();
    close(manager->getBodyParameters(planet).orbit.meanAnomaly, pausedAnomaly, 1e-12, "Pause freezes simulation");
    widget<QPushButton>(window, "pauseButton")->click();
    QThread::msleep(25);
    application.processEvents();
    require(manager->getBodyParameters(planet).orbit.meanAnomaly != pausedAnomaly, "Animation timer advances simulation");
    widget<QPushButton>(window, "pauseButton")->click();
    auto parameters = manager->getBodyParameters(planet);
    const Point before = manager->getObject(planet)->getCenter();
    manager->advanceOrbits(2.0);
    require((before - manager->getObject(planet)->getCenter()).length() > 0.1, "Orbit advances");
    const auto moonParameters = manager->getBodyParameters(moon);
    close((manager->getObject(moon)->getCenter() - manager->getObject(planet)->getCenter() - moonParameters.orbit.position()).length(), 0, 1e-10, "Satellite follows moving parent");
    bool rejected = false;
    try { manager->configureBody(planet, parameters, moon); }
    catch (const std::invalid_argument&) { rejected = true; }
    require(rejected, "Hierarchy cycle rejected");
    widget<QDoubleSpinBox>(window, "spinBox_planetRadius")->setValue(3.1);
    widget<QDoubleSpinBox>(window, "eccentricity")->setValue(0.45);
    widget<QDoubleSpinBox>(window, "spinBox_matSpecular")->setValue(0.7);
    widget<QPushButton>(window, "applyBodyButton")->click();
    parameters = manager->getBodyParameters(planet);
    close(parameters.radius, 3.1, 1e-10, "Selected radius edits geometry");
    close(parameters.orbit.eccentricity, 0.45, 1e-10, "Selected orbit edits");
    close(parameters.material.specular(), 0.7, 1e-6, "Selected material edits");
    const double preciseSpin = parameters.spinSpeed;
    widget<QDoubleSpinBox>(window, "spinBox_matAmbient")->setValue(0.45);
    widget<QPushButton>(window, "applyBodyButton")->click();
    close(manager->getBodyParameters(planet).spinSpeed, preciseSpin, 1e-14, "Unedited fields retain full model precision");
    widget<QTabWidget>(window, "editorTabs")->setCurrentIndex(1);
    application.processEvents();
    require(window.grab().save("/tmp/cg-demo-body.png"), "Save body editor screenshot");
    auto* orbitToggle = widget<QToolButton>(window, "orbitSettingsToggle");
    require(!orbitToggle->isChecked(), "Advanced orbit settings are collapsed initially");
    orbitToggle->click();
    application.processEvents();
    require(widget<QDoubleSpinBox>(window, "ascendingNode")->isVisible(), "Advanced orbital controls remain accessible");
    require(window.grab().save("/tmp/cg-body-expanded.png"), "Save expanded editor screenshot");
    orbitToggle->click();
    widget<QTabWidget>(window, "editorTabs")->setCurrentIndex(0);
    application.processEvents();
    require(window.grab().save("/tmp/cg-demo-system.png"), "Save system screenshot");
    QElapsedTimer renderTimer;
    renderTimer.start();
    for (int frame = 0; frame < 30; ++frame) {
        manager->advanceOrbits(1.0 / 60.0);
        window.grab();
    }
    std::cout << "Demo render mean: " << renderTimer.elapsed() / 30.0 << " ms/frame\n";
    auto* cameras = widget<QComboBox>(window, "cameraSelector");
    widget<QDoubleSpinBox>(window, "cameraPositionX")->setValue(20);
    widget<QPushButton>(window, "addCameraButton")->click();
    require(cameras->count() == 2, "Additional camera created");
    close(ManagerProvider::getCameraManager()->getActiveCamera()->getPosition().getX(), 20, 1e-10, "New camera active");
    cameras->setCurrentIndex(0);
    close(ManagerProvider::getCameraManager()->getActiveCamera()->getPosition().getX(), 0, 1e-10, "Camera switching restores independent state");
    widget<QTabWidget>(window, "editorTabs")->setCurrentIndex(2);
    application.processEvents();
    require(window.grab().save("/tmp/cg-demo-camera.png"), "Save camera editor screenshot");
    widget<QDoubleSpinBox>(window, "spinBox_starRadius")->setValue(6.0);
    close(manager->getBodyParameters(0).radius, 6.0, 1e-12, "Star radius edits");
    close(manager->getObject(0)->getCenter().length(), 0, 1e-12, "Star remains at origin");
    widget<QDoubleSpinBox>(window, "lightIntensity")->setValue(1.7);
    close(manager->getLightSource()->getColor().at(3), 1.7, 1e-6, "Light intensity edits");
    widget<QDoubleSpinBox>(window, "keplerConstant")->setValue(0.1);
    close(manager->getBodyParameters(moon).orbit.keplerConstant, 0.1, 1e-12, "Common Kepler coefficient propagates");
    auto* parents = widget<QComboBox>(window, "parentSelector");
    selector->setCurrentIndex(0);
    parents->setCurrentIndex(parents->findData(QVariant::fromValue<qulonglong>(planet)));
    widget<QDoubleSpinBox>(window, "spinBox_planetRadius")->setValue(0.5);
    widget<QDoubleSpinBox>(window, "spinBox_planetOrbitRadius")->setValue(7);
    require(!window.findChild<QComboBox*>("meshSelector"), "Only UV sphere is offered in editor");
    auto* detail = widget<QComboBox>(window, "detailSelector");
    require(detail->count() == 4 && detail->currentData().toSize() == QSize(32, 16), "New body offers research resolutions");
    detail->setCurrentIndex(2);
    widget<QPushButton>(window, "button_addPlanet")->click();
    const size_t added = selector->currentData().toULongLong();
    require(manager->getBodyParameters(added).geometryType == 0 && manager->getBodyParameters(added).slices == 64 &&
            manager->getBodyParameters(added).stacks == 32, "New body uses selected UV resolution");
    const auto detailBody = manager->getBodyParameters(added);
    const auto detailObject = manager->getObject(added);
    for (int slices : {16, 32, 64, 128}) {
        detail->setCurrentIndex(detail->findData(QSize(slices, slices / 2)));
        widget<QPushButton>(window, "applyBodyButton")->click();
        const auto changedBody = manager->getBodyParameters(added);
        require(changedBody.slices == size_t(slices) && changedBody.stacks == size_t(slices / 2), "Apply rebuilds selected mesh");
        require(manager->getObject(added) == detailObject, "LOD preserves body identity");
        close(changedBody.orbit.meanAnomaly, detailBody.orbit.meanAnomaly, 1e-12, "LOD preserves orbital phase");
        close(changedBody.spinAngle, detailBody.spinAngle, 1e-12, "LOD preserves spin phase");
    }
    auto invalidDetail = manager->getBodyParameters(added);
    invalidDetail.slices = 0;
    bool detailRejected = false;
    try { ConfigureBodyCommand(added, invalidDetail, planet).execute(); }
    catch (const std::invalid_argument&) { detailRejected = true; }
    require(detailRejected && manager->getBodyParameters(added).slices == 128, "Invalid resolution leaves mesh unchanged");
    window.grab().save("/tmp/cg-detail-editor.png");
    require(manager->getParent(added) == planet, "UI adds satellite to selected parent");
    auto camerasManager = ManagerProvider::getCameraManager();
    selector->setCurrentIndex(selector->findData(QVariant::fromValue<qulonglong>(planet)));
    widget<QPushButton>(window, "focusButton")->click();
    widget<QCheckBox>(window, "followBodyCheck")->setChecked(true);
    const Point relativeCamera = camerasManager->getActiveCamera()->getPosition() - manager->getObject(planet)->getCenter();
    manager->advanceOrbits(1.0);
    UpdateTrackingCommand{}.execute();
    close((camerasManager->getActiveCamera()->getTarget() - manager->getObject(planet)->getCenter()).length(), 0, 1e-10, "Tracking target moves with body");
    close((camerasManager->getActiveCamera()->getPosition() - manager->getObject(planet)->getCenter() - relativeCamera).length(), 0, 1e-10, "Tracking preserves camera offset");
    auto* viewport = window.findChild<Plane*>();
    require(viewport != nullptr, "Viewport exists");
    const QPointF click(viewport->width() * 0.5, viewport->height() * 0.5);
    require(viewport->pickBodyAt(click) == planet, "Ray picking selects focused planet");
    selector->setCurrentIndex(0);
    QMouseEvent press(QEvent::MouseButtonPress, click, click, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QMouseEvent release(QEvent::MouseButtonRelease, click, click, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(viewport, &press);
    QApplication::sendEvent(viewport, &release);
    require(selector->currentData().toULongLong() == planet, "Scene click synchronizes editor");
    widget<QPushButton>(window, "button_resetView")->click();
    require(!camerasManager->getTrackedBody(), "Fit stops tracking");
    require(camerasManager->getActiveCamera()->getPosition().length() > manager->getSystemRadius(), "Fit accommodates orbital bounds");
    widget<QCheckBox>(window, "showOrbitsCheck")->setChecked(false);
    require(!ManagerProvider::getDrawManager()->getShowOrbits(), "Orbit visibility switches renderer");
    auto starParameters = manager->getBodyParameters(0);
    starParameters.material.setR(0.25);
    starParameters.material.setSpecular(0.72);
    ConfigureBodyCommand(0, starParameters, 0).execute();
    widget<QDoubleSpinBox>(window, "lightIntensity")->setValue(2.1);
    close(manager->getBodyParameters(0).material.r(), 0.25, 1e-8, "Light editing preserves star surface color");
    close(manager->getBodyParameters(0).material.specular(), 0.72, 1e-6, "Light editing preserves star material");
    QTemporaryDir projectDirectory;
    require(projectDirectory.isValid(), "Temporary project directory");
    const QString savedPath = projectDirectory.filePath("test-system.json");
    widget<QCheckBox>(window, "followBodyCheck")->setChecked(true);
    window.saveProject(savedPath);
    const auto savedState = manager->captureState();
    const auto savedPlanet = manager->getBodyParameters(planet);
    const auto savedCameras = camerasManager->captureState();
    QFile savedFile(savedPath);
    require(savedFile.open(QIODevice::ReadOnly), "Read saved JSON");
    const auto savedDocument = QJsonDocument::fromJson(savedFile.readAll());
    savedFile.close();
    manager->advanceOrbits(3.0);
    manager->removeObject(planet);
    window.loadProject(savedPath);
    require(manager->captureState().bodies.size() == savedState.bodies.size(), "Load restores body count");
    require(manager->getParent(added) == planet && manager->getParent(moon) == planet, "Load restores hierarchy");
    require(manager->getBodyParameters(added).geometryType == 0 && manager->getBodyParameters(added).slices == 128 &&
            manager->getBodyParameters(added).stacks == 64, "Load restores UV sphere resolution");
    close(manager->getBodyParameters(planet).orbit.meanAnomaly,
          savedPlanet.orbit.meanAnomaly, 1e-10, "Load restores orbital phase");
    close(manager->getBodyParameters(planet).spinAngle, savedPlanet.spinAngle, 1e-12, "Load restores spin phase");
    close(manager->getBodyParameters(planet).material.ambient(), savedPlanet.material.ambient(), 1e-8, "Load restores material");
    for (const auto& savedCamera : savedCameras.cameras) {
        const auto restored = camerasManager->getCameras().at(savedCamera.id);
        close((restored->getPosition() - savedCamera.position).length(), 0, 1e-10, "Load restores camera position");
        close((restored->getTarget() - savedCamera.target).length(), 0, 1e-10, "Load restores camera target");
        close(restored->getFov(), savedCamera.fov, 1e-10, "Load restores camera field of view");
    }
    require(camerasManager->getCameras().size() == savedCameras.cameras.size(), "Load restores all cameras");
    require(camerasManager->getTrackedBody() == planet, "Load restores tracking");
    require(!ManagerProvider::getDrawManager()->getShowOrbits(), "Load restores orbit visibility");
    require(selector->currentData().toULongLong() == planet, "Load restores selection");
    auto expectRejected = [&](QJsonObject root, const char* message) {
        const QString corruptPath = projectDirectory.filePath("invalid.json");
        QFile corrupt(corruptPath);
        require(corrupt.open(QIODevice::WriteOnly), "Write invalid JSON");
        corrupt.write(QJsonDocument(root).toJson());
        corrupt.close();
        const auto before = manager->getObject(planet);
        const auto cameraBefore = camerasManager->getActiveCamera();
        bool rejected = false;
        try { LoadProjectCommand(corruptPath).execute(); } catch (const std::exception&) { rejected = true; }
        require(rejected, message);
        require(manager->getObject(planet) == before && camerasManager->getActiveCamera() == cameraBefore,
                "Invalid load leaves current scene and cameras untouched");
    };
    auto malformed = savedDocument.object();
    malformed["version"] = 2;
    expectRejected(malformed, "Unsupported version rejected");
    malformed = savedDocument.object();
    auto malformedBodies = malformed["bodies"].toArray();
    auto malformedBody = malformedBodies[1].toObject();
    malformedBody["parent"] = malformedBody["id"];
    malformedBodies[1] = malformedBody;
    malformed["bodies"] = malformedBodies;
    expectRejected(malformed, "Cyclic imported hierarchy rejected");
    malformed = savedDocument.object();
    auto malformedCameras = malformed["cameras"].toArray();
    auto malformedCamera = malformedCameras[0].toObject();
    malformedCamera["fov"] = 0;
    malformedCameras[0] = malformedCamera;
    malformed["cameras"] = malformedCameras;
    expectRejected(malformed, "Invalid imported camera rejected");
    application.processEvents();
    widget<QTabWidget>(window, "editorTabs")->setCurrentIndex(0);
    window.grab().save("/tmp/cg-improved-system.png");
    widget<QTabWidget>(window, "editorTabs")->setCurrentIndex(2);
    window.grab().save("/tmp/cg-improved-camera.png");
    auto* surprise = widget<QPushButton>(window, "surpriseButton");
    require(viewport, "Surprise viewport exists");
    const auto originalObject = manager->getObject(planet);
    const auto originalCameras = camerasManager->captureState();
    const auto originalBody = manager->getBodyParameters(planet);
    const auto originalSelection = selector->currentData();
    widget<QPushButton>(window, "pauseButton")->click();
    const auto pauseText = widget<QPushButton>(window, "pauseButton")->text();
    surprise->click();
    require(viewport->hasEffect(), "Surprise starts");
    require(!widget<QTabWidget>(window, "editorTabs")->isEnabled() && !selector->isEnabled(), "Editing blocked during effect");
    require(viewport->pickBodyAt(QPointF(100, 100)) == std::numeric_limits<size_t>::max(), "Picking blocked during effect");
    viewport->advanceEffect(1.7);
    viewport->grab().save("/tmp/cg-surprise-explosion.png");
    viewport->advanceEffect(1.5);
    const auto whiteFrame = viewport->grab().toImage();
    whiteFrame.save("/tmp/cg-surprise-flash.png");
    require(whiteFrame.pixelColor(10, 10) == QColor(Qt::white), "UI displays flash");
    viewport->advanceEffect(10);
    const auto blackFrame = viewport->grab().toImage();
    blackFrame.save("/tmp/cg-surprise-empty.png");
    require(blackFrame.pixelColor(10, 10) == QColor(Qt::black), "UI displays empty space");
    bool saveBlocked = false;
    try { window.saveProject(projectDirectory.filePath("effect.json")); }
    catch (const std::logic_error&) { saveBlocked = true; }
    require(saveBlocked && !QFile::exists(projectDirectory.filePath("effect.json")), "Effect cannot be saved as project");
    QThread::msleep(25);
    application.processEvents();
    require(manager->getObject(planet) == originalObject, "Effect leaves original objects untouched");
    close(manager->getBodyParameters(planet).orbit.meanAnomaly, originalBody.orbit.meanAnomaly, 1e-12, "Effect freezes orbital phase");
    close(manager->getBodyParameters(planet).spinAngle, originalBody.spinAngle, 1e-12, "Effect freezes axial rotation");
    surprise->click();
    require(!viewport->hasEffect() && selector->isEnabled(), "Return restores normal editing");
    require(selector->currentData() == originalSelection, "Return preserves selection");
    require(widget<QPushButton>(window, "pauseButton")->text() == pauseText, "Return preserves pause state");
    const auto returnedCameras = camerasManager->captureState();
    require(returnedCameras.activeId == originalCameras.activeId, "Return restores active camera");
    for (size_t index = 0; index < originalCameras.cameras.size(); ++index) {
        const auto& original = originalCameras.cameras[index];
        const auto& returned = returnedCameras.cameras[index];
        close((returned.position - original.position).length(), 0, 1e-12, "Return restores camera position");
        close((returned.target - original.target).length(), 0, 1e-12, "Return restores camera target");
        close(returned.fov, original.fov, 1e-12, "Return restores camera FOV");
        require(returned.trackedBody == original.trackedBody, "Return restores tracking");
    }
    surprise->click();
    surprise->click();
    require(!viewport->hasEffect(), "Surprise can be restarted and cancelled immediately");
    surprise->click();
    QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(&window, &escape);
    require(!viewport->hasEffect(), "Escape returns system during animation");
    widget<QPushButton>(window, "pauseButton")->click();
    selector->setCurrentIndex(selector->findData(QVariant::fromValue<qulonglong>(planet)));
    widget<QPushButton>(window, "button_removePlanet")->click();
    require(!manager->getObject(planet) && !manager->getObject(moon) && !manager->getObject(added), "Recursive delete removes whole subsystem");
    window.close();
}
}

int main(int argc, char** argv) {
    QApplication application(argc, argv);
    try {
        checkOrbits();
        checkGeometry();
        checkRendering();
        checkSurprise();
        checkInterface(application);
        std::cout << "PASS: Kepler laws, geometry, depth rendering, hierarchy, body editor, cameras and reversible surprise\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
