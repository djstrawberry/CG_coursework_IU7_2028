// Untimed equivalence check. The direct loop is a reference only, never timed.
#include "ExperimentScene.h"
#include "FrameReceiver.h"
#include "managers/draw/DrawManager.h"
#include "strategies/projection/default/DefaultProjectionStrategy.h"
#include "strategies/conversion/default/DefaultConvertCoordinatesStrategy.h"
#include "strategies/render/default/DefaultRenderStrategy.h"
#include <QCoreApplication>
#include <fstream>
#include <iostream>

class CaptureReceiver : public FrameReceiver {
public:
    std::vector<uint32_t> image;
    CaptureReceiver() : FrameReceiver(experiment::width, experiment::height) {}
    void drawFrame(size_t w, size_t h, const std::vector<uint32_t>& pixels) override {
        FrameReceiver::drawFrame(w, h, pixels);
        image = pixels; // Necessary only for this separate, untimed equivalence check.
    }
};
class CollectBodies : public BaseVisitor {
public:
    mutable std::vector<const SphereImpl*> bodies;
    void visit(SphereImpl& s) const override { bodies.push_back(&s); }
    void visit(ParametricSphereImpl& s) const override { visit(static_cast<SphereImpl&>(s)); }
    void visit(TessellatedSphereImpl& s) const override { visit(static_cast<SphereImpl&>(s)); }
    void visit(CameraImpl&) const override {}
    void visit(LightImpl&) const override {}
};
static void require(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}
int main(int argc, char** argv) {
    QCoreApplication application(argc, argv);
    try {
        if (argc != 2) throw std::runtime_error("Usage: validate_scene output.csv");
        std::ofstream out(argv[1]);
        out << "planets,slices,stacks,vertices_equal,pixels_equal,frame_checksum\n";
        experiment::installCamera();
        auto actual = std::make_shared<CaptureReceiver>();
        auto manager = ManagerProvider::getDrawManager();
        manager->setPainter(actual); manager->setShowOrbits(false);
        for (auto configuration : experiment::configurations()) {
            auto [count, slices, stacks] = configuration;
            experiment::prepare(configuration);
            auto collector = std::make_shared<CollectBodies>();
            ManagerProvider::getSceneManager()->accept(collector);
            require(collector->bodies.size() == size_t(count + 1), "Wrong scene body count");
            std::vector<std::shared_ptr<SphereImpl>> reference;
            for (int id = 0; id <= count; ++id) {
                auto body = std::make_shared<ParametricSphereImpl>(id == 0 ? 1 : .7,
                    id == 0 ? Point{} : experiment::center(id - 1), id == 0 ? 64 : slices, id == 0 ? 32 : stacks);
                body->setMaterial(experiment::material(id == 0));
                const auto* measured = collector->bodies[id];
                require(!measured->hasOrbit() && !measured->isSelected(), "Unexpected scene mode");
                require(measured->getRadius() == body->getRadius() && measured->getSlices() == body->getSlices() &&
                        measured->getStacks() == body->getStacks() && measured->getSpinAngle() == body->getSpinAngle() &&
                        measured->getAxialTilt() == body->getAxialTilt(), "Body parameters changed");
                const auto& av = measured->getVertices(); const auto& bv = body->getVertices();
                require(av.size() == bv.size(), "Vertex counts differ");
                for (size_t i = 0; i < av.size(); ++i)
                    require(av[i].getX() == bv[i].getX() && av[i].getY() == bv[i].getY() && av[i].getZ() == bv[i].getZ(),
                            "World vertices changed");
                reference.push_back(body);
            }
            manager->draw();
            auto expected = std::make_shared<CaptureReceiver>();
            DefaultRenderStrategy renderer;
            DefaultProjectionStrategy projection;
            DefaultConvertCoordinatesStrategy conversion;
            auto camera = experiment::camera();
            renderer.setLight(Point{}, {1, 1, 1, 1}); renderer.setShowOrbits(false); renderer.beginScene();
            for (const auto& body : reference) {
                std::vector<Point> projected;
                projection.project(*body, *camera, projected);
                conversion.convertPoint(projected, experiment::width, experiment::height);
                renderer.renderSphere(*body, projected, camera, experiment::width, experiment::height);
            }
            renderer.flushScene(expected);
            require(actual->received() && expected->received() && actual->image == expected->image,
                    "Frame pixels differ from the original scene");
            uint64_t checksum = 14695981039346656037ull;
            for (auto pixel : actual->image) { checksum ^= pixel; checksum *= 1099511628211ull; }
            out << count << ',' << slices << ',' << stacks << ",true,true," << checksum << '\n';
        }
        require(out.good(), "Cannot write validation results");
        std::cout << "PASS: exact world vertices and all framebuffer pixels match for all 24 configurations\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n'; return 1;
    }
}
