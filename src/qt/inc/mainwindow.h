#pragma once

#include <QMainWindow>
#include <QPushButton>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QTimer>
#include <QElapsedTimer>
#include <memory>
#include <vector>
#include <cstddef>
#include <QComboBox>
#include <QTreeWidget>
#include <QTabWidget>
#include <limits>
#include <QCheckBox>
#include <map>
#include "../../visitors/params/BodyStateVisitor.h"
#include "plane.h"
#include "../../facade/Facade.h"
#include "../../point/Point.h"
#include "../../managers/camera/CameraManager.h"

QT_BEGIN_NAMESPACE

namespace Ui
{
    class MainWindow;
}

QT_END_NAMESPACE

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;
    void saveProject(const QString& path);
    void loadProject(const QString& path);

private slots:
    void onStarParamsChanged();
    void onLightParamsChanged();
    void onLightColorChanged();
    void onCameraResetPressed();
    void onAddPlanetPressed();
    void onRemovePlanetPressed();
    void onOrbitTick();

private:
    Ui::MainWindow *ui;
    void setupConnections();
    void setupWidgetLimits();
    void setupUI();
    void initializeScene();
    void startOrbitAnimation();
    void onPlanetColorClicked();
    void updatePlanetColorButton();
    void updateLightColorButton();
    Point getStarCenter() const;
    void syncPlanetOrbitCenters(const Point& starCenter);
    void setupEditor();
    void refreshBodies(size_t selected = std::numeric_limits<size_t>::max());
    void loadSelectedBody();
    void applySelectedBody();
    void loadDemo();
    void updatePeriod();
    void syncCameraFields();
    void reportError(const std::exception& error);
    void setupProjectActions();
    void toggleSurprise();
    void restoreSurprise();
    BodyParameters editorParameters(const BodyParameters& original, bool creating) const;

    static constexpr size_t kStarObjectId = 0;

    Plane* m_viewport;
    std::shared_ptr<Facade> m_facade;
    std::vector<size_t> m_planetIds;

    QPushButton* m_planetColorButton;
    QColor m_currentPlanetColor;
    QColor m_currentLightColor = QColor(255, 255, 255);

    QDoubleSpinBox* m_starRadiusBox;
    QDoubleSpinBox* m_starPosXBox;
    QDoubleSpinBox* m_starPosYBox;
    QDoubleSpinBox* m_starPosZBox;

    QDoubleSpinBox* m_matAmbientBox;
    QDoubleSpinBox* m_matDiffuseBox;
    QDoubleSpinBox* m_matSpecularBox;

    QDoubleSpinBox* m_planetRadiusBox;
    QDoubleSpinBox* m_planetOrbitRadiusBox;
    QDoubleSpinBox* m_planetOrbitAngleBox;
    QDoubleSpinBox* m_planetOrbitSpeedBox;
    QDoubleSpinBox* m_planetColorRBox;
    QDoubleSpinBox* m_planetColorGBox;
    QDoubleSpinBox* m_planetColorBBox;
    QLabel* m_planetCountLabel;

    QPushButton* m_lightColorPickerBtn;
    QPushButton* m_addPlanetBtn;
    QPushButton* m_removePlanetBtn;
    QPushButton* m_resetCameraBtn;

    QTimer* m_orbitTimer;
    QElapsedTimer m_frameTimer;
    QComboBox* m_bodySelector;
    QComboBox* m_parentSelector;
    QComboBox* m_surfaceSelector;
    QComboBox* m_detailSelector;
    QComboBox* m_cameraSelector;
    QTreeWidget* m_bodyTree;
    QTabWidget* m_tabs;
    QDoubleSpinBox* m_eccentricityBox;
    QDoubleSpinBox* m_inclinationBox;
    QDoubleSpinBox* m_nodeBox;
    QDoubleSpinBox* m_periapsisBox;
    QDoubleSpinBox* m_spinBox;
    QDoubleSpinBox* m_tiltBox;
    QDoubleSpinBox* m_shininessBox;
    QDoubleSpinBox* m_keplerBox;
    QDoubleSpinBox* m_timeScaleBox;
    QDoubleSpinBox* m_lightIntensityBox;
    QDoubleSpinBox* m_cameraPosition[3];
    QDoubleSpinBox* m_cameraTarget[3];
    QDoubleSpinBox* m_cameraFov;
    QPushButton* m_pauseButton;
    QPushButton* m_surpriseButton;
    std::optional<CameraState> m_surpriseCameraState;
    QLabel* m_statusLabel;
    bool m_paused = false;
    bool m_loading = false;
    size_t m_bodySerial = 0;
    double m_simulationTime = 0.0;
    QCheckBox* m_showOrbitsCheck;
    QCheckBox* m_followCheck;
    QString m_projectPath;
    std::map<QDoubleSpinBox*, double> m_loadedValues;
    QColor m_loadedColor;
};
