// Real application frame pipeline; all production sources remain unchanged.
#include "ExperimentScene.h"
#include "FrameReceiver.h"
#include "managers/draw/DrawManager.h"
#include <QCoreApplication>
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>

int main(int argc, char** argv) {
    QCoreApplication application(argc, argv);
    try {
        if (argc != 2) throw std::runtime_error("Usage: benchmark output.csv");
        std::ofstream out(argv[1]);
        if (!out) throw std::runtime_error("Cannot open measurement output");
        out << "round,planets,slices,stacks,frame,time_ms\n" << std::setprecision(17);
        auto receiver = std::make_shared<FrameReceiver>(experiment::width, experiment::height);
        auto drawManager = ManagerProvider::getDrawManager();
        drawManager->setPainter(receiver);
        drawManager->setShowOrbits(false);
        experiment::installCamera();
        auto configurations = experiment::configurations();
        std::mt19937 random(20261206);
        for (int round = 1; round <= 3; ++round) {
            std::shuffle(configurations.begin(), configurations.end(), random);
            for (const auto& configuration : configurations) {
                const auto [count, slices, stacks] = configuration;
                experiment::prepare(configuration); // Models and setup are untimed.
                for (int frame = -10; frame < 50; ++frame) {
                    const auto start = std::chrono::steady_clock::now();
                    drawManager->draw();
                    const auto finish = std::chrono::steady_clock::now();
                    const double ms = std::chrono::duration<double, std::milli>(finish - start).count();
                    if (!receiver->received()) throw std::runtime_error("Frame was not delivered");
                    if (frame >= 0)
                        out << round << ',' << count << ',' << slices << ',' << stacks << ',' << frame << ',' << ms << '\n';
                }
                out.flush();
                if (!out) throw std::runtime_error("Cannot write measurements");
                std::cerr << "round=" << round << " N=" << count << " mesh=" << slices << 'x' << stacks << '\n';
            }
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n'; return 1;
    }
}
