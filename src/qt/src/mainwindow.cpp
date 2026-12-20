#include "../inc/mainwindow.h"
#include "ui_mainwindow.h"
#include "../../managers/ManagerProvider.h"
#include "../../managers/camera/CameraManager.h"
#include "../../managers/scene/SceneManager.h"
#include "../../commands/object/ObjectCommand.h"
#include "../../commands/camera/CameraCommand.h"
#include "../../commands/light/LightCommand.h"
#include "../../commands/project/ProjectCommand.h"
#include "../../strategies/effects/SurpriseEffect.h"
#include <QShortcut>
#include <QFileDialog>
#include <QFileInfo>
#include <QMenuBar>
#include <QStatusBar>
#include <QAction>
#include <QToolButton>
#include <QColorDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QMessageBox>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <numbers>
#include <functional>

namespace {
constexpr size_t newBodyId = std::numeric_limits<size_t>::max();
constexpr double radians = std::numbers::pi / 180.0;
QDoubleSpinBox* numberBox(const QString& name, double minimum, double maximum, double value, int decimals = 2) {
    auto* box = new QDoubleSpinBox;
    box->setObjectName(name);
    box->setDecimals(decimals);
    box->setRange(minimum, maximum);
    box->setValue(value);
    box->setKeyboardTracking(false);
    return box;
}

QWidget* foldout(const QString& title, QWidget* content, const QString& name) {
    auto* container = new QWidget;
    auto* layout = new QVBoxLayout(container);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    auto* toggle = new QToolButton;
    toggle->setObjectName(name);
    toggle->setText(title);
    toggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    toggle->setArrowType(Qt::RightArrow);
    toggle->setCheckable(true);
    toggle->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    content->hide();
    layout->addWidget(toggle);
    layout->addWidget(content);
    QObject::connect(toggle, &QToolButton::toggled, content, [toggle, content](bool expanded) {
        toggle->setArrowType(expanded ? Qt::DownArrow : Qt::RightArrow);
        content->setVisible(expanded);
    });
    return container;
}
}

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent), ui(new Ui::MainWindow), m_facade(std::make_shared<Facade>()) {
    ui->setupUi(this);
    setWindowTitle("Конструктор планетных систем");
    setStyleSheet(styleSheet() + R"(
        QWidget { background-color: #0b0f19; color: #ced7e5; }
        QScrollArea { border: none; }
        QComboBox, QTreeWidget { background-color: #111b2d; color: #e1e9f5;
            border: 1px solid #2d3d5a; border-radius: 4px; padding: 5px; }
        QComboBox QAbstractItemView { background-color: #111b2d; color: #e1e9f5;
            selection-background-color: #254366; }
        QTreeWidget::item:selected { background-color: #254366; }
        QHeaderView::section { background-color: #17253a; color: #91bce8; border: none; padding: 5px; }
        QTabWidget::pane { border: 1px solid #263750; border-radius: 4px; }
        QTabBar::tab { background-color: #101b2d; color: #91a8c3; padding: 9px 16px; }
        QTabBar::tab:selected { background-color: #223b5b; color: #ffffff; }
        QScrollBar:vertical { background-color: #101b2d; width: 10px; }
        QScrollBar::handle:vertical { background-color: #354c6c; min-height: 30px; }
        QLabel { font-size: 12px; }
        QToolButton { background: transparent; color: #a8bad0; border: none;
            padding: 9px 3px; text-align: left; font-size: 12px; }
        QToolButton:hover { color: #ffffff; background: #142139; border-radius: 4px; }
        QPushButton#applyBodyButton, QPushButton#button_addPlanet {
            background: #205b86; border: 1px solid #347cac; color: white; }
        QPushButton#button_removePlanet { background: transparent; color: #dc9292;
            border: 1px solid #43313b; }
    )");
    m_viewport = new Plane(this);
    delete ui->horizontalLayout_main->replaceWidget(ui->graphicsView, m_viewport);
    delete ui->graphicsView;
    m_starRadiusBox = ui->spinBox_starRadius;
    m_starPosXBox = ui->spinBox_starX;
    m_starPosYBox = ui->spinBox_starY;
    m_starPosZBox = ui->spinBox_starZ;
    m_matAmbientBox = ui->spinBox_matAmbient;
    m_matDiffuseBox = ui->spinBox_matDiffuse;
    m_matSpecularBox = ui->spinBox_matSpecular;
    m_planetRadiusBox = ui->spinBox_planetRadius;
    m_planetOrbitRadiusBox = ui->spinBox_planetOrbitRadius;
    m_planetOrbitAngleBox = ui->spinBox_planetOrbitAngle;
    m_planetOrbitSpeedBox = ui->spinBox_planetOrbitSpeed;
    m_planetColorButton = ui->button_pickPlanetColor;
    m_lightColorPickerBtn = ui->button_pickColor;
    m_planetCountLabel = ui->label_planetCount;
    m_addPlanetBtn = ui->button_addPlanet;
    m_removePlanetBtn = ui->button_removePlanet;
    m_resetCameraBtn = ui->button_resetView;
    m_currentPlanetColor = QColor(70, 140, 220);
    setupWidgetLimits();
    setupEditor();
    setupConnections();
    setupProjectActions();
    initializeScene();
    updatePlanetColorButton();
    updateLightColorButton();
    refreshBodies();
}

MainWindow::~MainWindow() { delete ui; }

void MainWindow::setupWidgetLimits() {
    m_starRadiusBox->setRange(0.1, 50.0);
    m_starRadiusBox->setValue(5.0);
    for (auto* box : {m_starPosXBox, m_starPosYBox, m_starPosZBox}) {
        box->setValue(0);
        box->hide();
    }
    ui->label_2->hide();
    ui->label_3->hide();
    ui->label_4->hide();
    for (auto* box : {m_matAmbientBox, m_matDiffuseBox, m_matSpecularBox}) {
        box->setRange(0, 1);
        box->setSingleStep(0.05);
    }
    m_matAmbientBox->setValue(0.3);
    m_matDiffuseBox->setValue(0.8);
    m_matSpecularBox->setValue(0.35);
    m_planetRadiusBox->setRange(0.1, 50);
    m_planetRadiusBox->setValue(2);
    m_planetOrbitRadiusBox->setRange(0.2, 300);
    m_planetOrbitRadiusBox->setValue(20);
    m_planetOrbitAngleBox->setRange(-180, 180);
    m_planetOrbitAngleBox->setSuffix("°");
    m_planetOrbitSpeedBox->setRange(0, 1000000);
    m_planetOrbitSpeedBox->setReadOnly(true);
    m_planetOrbitSpeedBox->setButtonSymbols(QAbstractSpinBox::NoButtons);
    m_planetOrbitSpeedBox->setSuffix(" с");
    ui->label_9->setText("Большая полуось, а. е.:");
    ui->label_10->setText("Средняя аномалия M:");
    ui->label_11->setText("Период (расчёт):");
    ui->label_5->setText("Фоновое отражение:");
    ui->label_6->setText("Диффузное:");
    ui->label_7->setText("Зеркальное:");
    m_resetCameraBtn->setText("Общий вид");
    for (auto* box : findChildren<QDoubleSpinBox*>()) box->setKeyboardTracking(false);
}

void MainWindow::setupEditor() {
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setMinimumWidth(330);
    scroll->setMaximumWidth(370);
    ui->horizontalLayout_main->removeWidget(ui->panelContainer);
    ui->panelContainer->setMinimumWidth(310);
    ui->panelContainer->setMaximumWidth(16777215);
    scroll->setWidget(ui->panelContainer);
    ui->horizontalLayout_main->addWidget(scroll);
    auto* sidebar = ui->verticalLayout_sidebar;
    while (auto* item = sidebar->takeAt(0)) delete item;
    auto* selectionRow = new QHBoxLayout;
    m_bodySelector = new QComboBox;
    m_bodySelector->setObjectName("bodySelector");
    m_bodySelector->setToolTip("Выберите тело в списке или щелчком на сцене");
    selectionRow->addWidget(m_bodySelector, 1);
    auto* newButton = new QToolButton;
    newButton->setText("+");
    newButton->setToolTip("Новая планета");
    newButton->setObjectName("newBodyButton");
    newButton->setFixedSize(32, 32);
    newButton->setStyleSheet("QToolButton { font-size: 20px; padding: 0; }");
    selectionRow->addWidget(newButton);
    sidebar->addLayout(selectionRow);
    m_tabs = new QTabWidget;
    m_tabs->setObjectName("editorTabs");
    sidebar->addWidget(m_tabs);
    m_surpriseButton = new QPushButton("Сюрприз!");
    m_surpriseButton->setObjectName("surpriseButton");
    m_surpriseButton->setToolTip("Небольшой космический финал. Систему можно вернуть кнопкой или Esc");
    sidebar->addWidget(m_surpriseButton);
    connect(m_surpriseButton, &QPushButton::clicked, this, &MainWindow::toggleSurprise);
    auto* escape = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    connect(escape, &QShortcut::activated, this, &MainWindow::restoreSurprise);
    auto* systemPage = new QWidget;
    auto* bodyPage = new QWidget;
    auto* cameraPage = new QWidget;
    auto* systemLayout = new QVBoxLayout(systemPage);
    auto* bodyLayout = new QVBoxLayout(bodyPage);
    auto* cameraLayout = new QVBoxLayout(cameraPage);
    auto addPage = [this](QWidget* page, const QString& title) {
        auto* area = new QScrollArea;
        area->setWidgetResizable(true);
        area->setWidget(page);
        m_tabs->addTab(area, title);
    };
    addPage(systemPage, "Система");
    addPage(bodyPage, "Тело");
    addPage(cameraPage, "Камера");
    systemLayout->setSpacing(14);
    bodyLayout->setSpacing(14);
    cameraLayout->setSpacing(14);
    m_keplerBox = numberBox("keplerConstant", 0.0001, 100, 0.05, 4);
    m_keplerBox->setToolTip("Общий коэффициент Cₖ = T²/a³, с²/(а. е.)³. Меньше Cₖ — быстрее обращение.");
    m_lightIntensityBox = numberBox("lightIntensity", 0, 5, 1);
    ui->gridLayout_star->addWidget(new QLabel("Яркость:"), 6, 0);
    ui->gridLayout_star->addWidget(m_lightIntensityBox, 6, 1);
    m_bodyTree = new QTreeWidget;
    m_bodyTree->setObjectName("bodyTree");
    m_bodyTree->setHeaderHidden(true);
    m_bodyTree->setMinimumHeight(170);
    m_bodyTree->setMaximumHeight(260);
    systemLayout->addWidget(m_bodyTree);
    auto* animationForm = new QFormLayout;
    m_timeScaleBox = numberBox("timeScale", 0.01, 100, 1);
    m_timeScaleBox->setSuffix(" ×");
    animationForm->addRow("Скорость:", m_timeScaleBox);
    systemLayout->addLayout(animationForm);
    m_pauseButton = new QPushButton("Пауза");
    m_pauseButton->setObjectName("pauseButton");
    systemLayout->addWidget(m_pauseButton);
    auto* demoButton = new QPushButton("Демо-система");
    demoButton->setObjectName("demoButton");
    systemLayout->addWidget(demoButton);
    m_showOrbitsCheck = new QCheckBox("Орбиты");
    m_showOrbitsCheck->setObjectName("showOrbitsCheck");
    m_showOrbitsCheck->setChecked(true);
    systemLayout->addWidget(m_showOrbitsCheck);
    ui->group_star->setTitle("");
    ui->group_star->setStyleSheet("QGroupBox { border: none; margin-top: 0; padding-top: 0; }");
    systemLayout->addWidget(foldout("Звезда и свет", ui->group_star, "starSettingsToggle"));
    auto* modelSettings = new QWidget;
    auto* modelForm = new QFormLayout(modelSettings);
    modelForm->addRow("Коэффициент Кеплера:", m_keplerBox);
    systemLayout->addWidget(foldout("Параметры модели", modelSettings, "modelSettingsToggle"));
    m_statusLabel = new QLabel;
    m_statusLabel->setWordWrap(true);
    systemLayout->addWidget(m_statusLabel);
    systemLayout->addStretch();

    ui->group_planets->hide();
    auto* basicBody = new QWidget;
    auto* basicForm = new QFormLayout(basicBody);
    basicForm->setContentsMargins(0, 0, 0, 0);
    basicForm->setVerticalSpacing(12);
    auto* orbitSettings = new QWidget;
    auto* parameters = new QGridLayout(orbitSettings);
    m_parentSelector = new QComboBox;
    m_parentSelector->setObjectName("parentSelector");
    m_surfaceSelector = new QComboBox;
    m_surfaceSelector->setObjectName("surfaceSelector");
    m_surfaceSelector->addItems({"Каменистая", "Газовый гигант", "Ледяная"});
    m_detailSelector = new QComboBox;
    m_detailSelector->setObjectName("detailSelector");
    m_detailSelector->setToolTip("Разбиения UV-сферы по долготе и полярному углу. Больше разбиений — плавнее контур, но медленнее отрисовка");
    m_eccentricityBox = numberBox("eccentricity", 0, 0.95, 0.2, 3);
    m_inclinationBox = numberBox("inclination", 0, 180, 0);
    m_nodeBox = numberBox("ascendingNode", -180, 180, 0);
    m_periapsisBox = numberBox("periapsis", -180, 180, 0);
    m_spinBox = numberBox("spinSpeed", -180, 180, 20);
    m_tiltBox = numberBox("axialTilt", -180, 180, 10);
    basicForm->addRow("Радиус:", m_planetRadiusBox);
    basicForm->addRow("Детализация:", m_detailSelector);
    basicForm->addRow("Тип:", m_surfaceSelector);
    basicForm->addRow("Цвет:", m_planetColorButton);
    basicForm->addRow("Вокруг:", m_parentSelector);
    m_parentSelector->setToolTip("Выберите звезду для планеты или планету для её спутника");
    basicForm->addRow("Размер орбиты:", m_planetOrbitRadiusBox);
    m_planetOrbitRadiusBox->setSuffix(" а. е.");
    m_planetOrbitRadiusBox->setToolTip("Большая полуось эллиптической орбиты");
    basicForm->addRow("Эксцентриситет:", m_eccentricityBox);
    m_eccentricityBox->setToolTip("0 — окружность; ближе к 1 — более вытянутый эллипс");
    bodyLayout->addWidget(basicBody);
    int row = 0;
    auto addRow = [&](const QString& label, QWidget* widget) {
        parameters->addWidget(new QLabel(label), row, 0);
        parameters->addWidget(widget, row++, 1);
    };
    addRow("Положение M:", m_planetOrbitAngleBox);
    m_planetOrbitAngleBox->setToolTip("Средняя аномалия: положение планеты на орбите в градусах");
    addRow("Период:", m_planetOrbitSpeedBox);
    addRow("Наклон i, °:", m_inclinationBox);
    addRow("Узел Ω, °:", m_nodeBox);
    addRow("Перицентр ω, °:", m_periapsisBox);
    addRow("Вращение, °/с:", m_spinBox);
    addRow("Наклон оси, °:", m_tiltBox);
    bodyLayout->addWidget(foldout("Орбита и вращение", orbitSettings, "orbitSettingsToggle"));
    auto* applyButton = new QPushButton("Применить");
    applyButton->setObjectName("applyBodyButton");
    m_shininessBox = numberBox("shininess", 1, 256, 40);
    ui->gridLayout_material->addWidget(new QLabel("Блеск:"), 3, 0);
    ui->gridLayout_material->addWidget(m_shininessBox, 3, 1);
    ui->label_5->setText("Фоновое:");
    ui->group_material->setTitle("");
    ui->group_material->setStyleSheet("QGroupBox { border: none; margin-top: 0; padding-top: 0; }");
    bodyLayout->addWidget(foldout("Материал", ui->group_material, "materialSettingsToggle"));
    auto* bodyActions = new QHBoxLayout;
    m_addPlanetBtn->setText("Добавить");
    m_removePlanetBtn->setText("Удалить");
    m_removePlanetBtn->setToolTip("Удалить тело вместе с его спутниками");
    bodyActions->addWidget(m_addPlanetBtn);
    bodyActions->addWidget(applyButton);
    bodyActions->addWidget(m_removePlanetBtn);
    bodyLayout->addLayout(bodyActions);
    m_planetCountLabel->hide();
    bodyLayout->addStretch();

    ui->group_view->hide();
    m_cameraSelector = new QComboBox;
    m_cameraSelector->setObjectName("cameraSelector");
    cameraLayout->addWidget(m_cameraSelector);
    auto* cameraDetails = new QWidget;
    auto* cameraDetailsLayout = new QVBoxLayout(cameraDetails);
    auto* cameraForm = new QFormLayout;
    const QStringList axes{"X", "Y", "Z"};
    for (int axis = 0; axis < 3; ++axis) {
        m_cameraPosition[axis] = numberBox("cameraPosition" + axes[axis], -2000, 2000, axis == 1 ? -65 : (axis == 2 ? 45 : 0));
        m_cameraTarget[axis] = numberBox("cameraTarget" + axes[axis], -1000, 1000, 0);
        cameraForm->addRow("Положение " + axes[axis] + ":", m_cameraPosition[axis]);
    }
    for (int axis = 0; axis < 3; ++axis) cameraForm->addRow("Цель " + axes[axis] + ":", m_cameraTarget[axis]);
    m_cameraFov = numberBox("cameraFov", 15, 110, 60);
    cameraForm->addRow("Угол обзора, °:", m_cameraFov);
    cameraDetailsLayout->addLayout(cameraForm);
    auto* applyCamera = new QPushButton("Применить");
    applyCamera->setObjectName("applyCameraButton");
    auto* addCamera = new QPushButton("Новая камера");
    addCamera->setObjectName("addCameraButton");
    auto* focusButton = new QPushButton("К выбранному телу");
    focusButton->setObjectName("focusButton");
    cameraDetailsLayout->addWidget(applyCamera);
    cameraDetailsLayout->addWidget(addCamera);
    cameraLayout->addWidget(m_resetCameraBtn);
    cameraLayout->addWidget(focusButton);
    m_followCheck = new QCheckBox("Следить за телом");
    m_followCheck->setObjectName("followBodyCheck");
    cameraLayout->addWidget(m_followCheck);
    cameraLayout->addWidget(foldout("Положение камеры", cameraDetails, "cameraSettingsToggle"));
    m_viewport->setToolTip("ЛКМ — выбрать тело; перетаскивание ЛКМ — вращать камеру; колесо — приближать; ПКМ — перемещать");
    cameraLayout->addStretch();

    connect(applyButton, &QPushButton::clicked, this, &MainWindow::applySelectedBody);
    connect(newButton, &QToolButton::clicked, this, [this] {
        m_bodySelector->setCurrentIndex(0);
        m_tabs->setCurrentIndex(1);
    });
    connect(demoButton, &QPushButton::clicked, this, &MainWindow::loadDemo);
    connect(m_bodySelector, &QComboBox::currentIndexChanged, this, &MainWindow::loadSelectedBody);
    connect(m_pauseButton, &QPushButton::clicked, this, [this] {
        m_paused = !m_paused;
        m_pauseButton->setText(m_paused ? "Продолжить" : "Пауза");
    });
    connect(m_bodyTree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* item, int) {
        const int index = m_bodySelector->findData(item->data(0, Qt::UserRole));
        if (index >= 0) m_bodySelector->setCurrentIndex(index);
        m_tabs->setCurrentIndex(1);
    });
    connect(m_cameraSelector, &QComboBox::currentIndexChanged, this, [this] {
        m_facade->execute(std::make_shared<ActivateCameraCommand>(m_cameraSelector->currentData().toULongLong()));
        auto camera = ManagerProvider::getCameraManager()->getActiveCamera();
        if (!camera) return;
        const Point position = camera->getPosition();
        const Point target = camera->getTarget();
        const double positions[]{position.getX(), position.getY(), position.getZ()};
        const double targets[]{target.getX(), target.getY(), target.getZ()};
        for (int axis = 0; axis < 3; ++axis) {
            m_cameraPosition[axis]->setValue(positions[axis]);
            m_cameraTarget[axis]->setValue(targets[axis]);
        }
        m_cameraFov->setValue(camera->getFov());
        syncCameraFields();
        m_viewport->update();
    });
    connect(m_viewport, &Plane::cameraChanged, this, &MainWindow::syncCameraFields);
    connect(m_viewport, &Plane::bodyPicked, this, [this](qulonglong id) {
        const int index = m_bodySelector->findData(QVariant::fromValue<qulonglong>(id));
        m_bodySelector->setCurrentIndex(std::max(0, index));
        if (index > 0) m_tabs->setCurrentIndex(1);
    });
    connect(m_showOrbitsCheck, &QCheckBox::toggled, this, [this](bool visible) {
        m_facade->execute(std::make_shared<SetOrbitVisibilityCommand>(visible));
        m_viewport->update();
    });
    connect(m_followCheck, &QCheckBox::toggled, this, [this](bool enabled) {
        const size_t id = m_bodySelector->currentData().toULongLong();
        if (enabled && id == newBodyId) {
            QSignalBlocker blocker(m_followCheck);
            m_followCheck->setChecked(false);
            statusBar()->showMessage("Сначала выберите тело в списке или на сцене", 5000);
            return;
        }
        m_facade->execute(std::make_shared<TrackBodyCommand>(enabled ? std::optional<size_t>(id) : std::nullopt));
        syncCameraFields();
        m_viewport->update();
    });
    auto cameraParameters = [this](bool create) {
        const Point position(m_cameraPosition[0]->value(), m_cameraPosition[1]->value(), m_cameraPosition[2]->value());
        const Point target(m_cameraTarget[0]->value(), m_cameraTarget[1]->value(), m_cameraTarget[2]->value());
        if ((position - target).length() < 0.1) {
            QMessageBox::warning(this, "Камера", "Положение камеры и цель должны различаться.");
            return;
        }
        if (create) {
            auto command = std::make_shared<AddCameraCommand>(position, target, m_cameraFov->value());
            m_facade->execute(command);
            m_cameraSelector->addItem(QString("Камера %1").arg(m_cameraSelector->count() + 1), QVariant::fromValue<qulonglong>(command->getAssignedId()));
            m_cameraSelector->setCurrentIndex(m_cameraSelector->count() - 1);
        } else {
            m_facade->execute(std::make_shared<TrackBodyCommand>(std::nullopt));
            m_facade->execute(std::make_shared<SetActiveCameraDetailsCommand>(position, target, m_cameraFov->value()));
        }
        syncCameraFields();
        m_viewport->update();
    };
    connect(applyCamera, &QPushButton::clicked, this, [cameraParameters] { cameraParameters(false); });
    connect(addCamera, &QPushButton::clicked, this, [cameraParameters] { cameraParameters(true); });
    connect(focusButton, &QPushButton::clicked, this, [this] {
        auto object = ManagerProvider::getSceneManager()->getObject(m_bodySelector->currentData().toULongLong());
        if (!object) return;
        const auto parameters = ManagerProvider::getSceneManager()->getBodyParameters(m_bodySelector->currentData().toULongLong());
        const Point center = object->getCenter();
        m_facade->execute(std::make_shared<TrackBodyCommand>(std::nullopt));
        m_facade->execute(std::make_shared<SetActiveCameraDetailsCommand>(
            center + Point(0, -parameters.radius * 6, parameters.radius * 3), center, 60));
        syncCameraFields();
        m_viewport->update();
    });
    connect(m_surfaceSelector, &QComboBox::activated, this, [this](int type) {
        const QColor colors[]{QColor(70, 140, 220), QColor(210, 156, 96), QColor(140, 210, 230)};
        m_currentPlanetColor = colors[type];
        updatePlanetColorButton();
    });
}

void MainWindow::setupConnections() {
    connect(m_starRadiusBox, &QDoubleSpinBox::valueChanged, this, &MainWindow::onStarParamsChanged);
    connect(m_lightIntensityBox, &QDoubleSpinBox::valueChanged, this, &MainWindow::onLightParamsChanged);
    connect(m_keplerBox, &QDoubleSpinBox::valueChanged, this, [this] {
        m_facade->execute(std::make_shared<SetKeplerConstantCommand>(m_keplerBox->value()));
        updatePeriod();
    });
    connect(m_planetOrbitRadiusBox, &QDoubleSpinBox::valueChanged, this, &MainWindow::updatePeriod);
    connect(m_lightColorPickerBtn, &QPushButton::clicked, this, &MainWindow::onLightColorChanged);
    connect(m_planetColorButton, &QPushButton::clicked, this, &MainWindow::onPlanetColorClicked);
    connect(m_addPlanetBtn, &QPushButton::clicked, this, &MainWindow::onAddPlanetPressed);
    connect(m_removePlanetBtn, &QPushButton::clicked, this, &MainWindow::onRemovePlanetPressed);
    connect(m_resetCameraBtn, &QPushButton::clicked, this, &MainWindow::onCameraResetPressed);
}

void MainWindow::initializeScene() {
    auto command = std::make_shared<AddCameraCommand>(Point(0, -65, 45), Point{}, 60);
    m_facade->execute(command);
    m_cameraSelector->addItem("Камера 1", QVariant::fromValue<qulonglong>(command->getAssignedId()));
    m_facade->execute(std::make_shared<ActivateCameraCommand>(command->getAssignedId()));
    onStarParamsChanged();
    updatePeriod();
    startOrbitAnimation();
}

void MainWindow::startOrbitAnimation() {
    m_orbitTimer = new QTimer(this);
    connect(m_orbitTimer, &QTimer::timeout, this, &MainWindow::onOrbitTick);
    m_frameTimer.start();
    m_orbitTimer->start(16);
}

void MainWindow::onOrbitTick() {
    const double elapsed = m_frameTimer.restart() / 1000.0;
    if (m_viewport->hasEffect()) {
        m_viewport->advanceEffect(elapsed);
        return;
    }
    const double seconds = elapsed * m_timeScaleBox->value();
    if (!m_paused) {
        m_facade->execute(std::make_shared<AdvanceOrbitsCommand>(seconds));
        m_simulationTime += seconds;
    }
    m_facade->execute(std::make_shared<UpdateTrackingCommand>());
    if (ManagerProvider::getCameraManager()->getTrackedBody()) syncCameraFields();
    else if (m_followCheck->isChecked()) {
        QSignalBlocker blocker(m_followCheck);
        m_followCheck->setChecked(false);
    }
    m_statusLabel->setText(QString("%1 с").arg(m_simulationTime, 0, 'f', 1));
    m_viewport->update();
}

void MainWindow::toggleSurprise() {
    if (m_surpriseCameraState) {
        restoreSurprise();
        return;
    }
    try {
        auto scene = ManagerProvider::getSceneManager();
        auto cameras = ManagerProvider::getCameraManager();
        auto camera = cameras->getActiveCamera();
        std::vector<EffectBody> bodies;
        for (const auto& [id, object] : scene->getObjects()) {
            if (!object->isVisible()) continue;
            const auto body = scene->getBodyParameters(id);
            bodies.push_back({object->getCenter(), body.radius,
                QColor::fromRgbF(body.material.r(), body.material.g(), body.material.b())});
        }
        auto effect = std::make_unique<SurpriseEffect>(bodies,
            EffectCamera{camera->getPosition(), camera->getTarget(), camera->getFov()}, scene->getSystemRadius());
        m_surpriseCameraState = cameras->captureState();
        m_facade->execute(std::make_shared<TrackBodyCommand>(std::nullopt));
        m_viewport->setEffect(std::move(effect));
        m_tabs->setEnabled(false);
        m_bodySelector->setEnabled(false);
        findChild<QToolButton*>("newBodyButton")->setEnabled(false);
        menuBar()->setEnabled(false);
        m_surpriseButton->setText("Вернуть систему");
        m_frameTimer.restart();
    } catch (const std::exception& error) { reportError(error); }
}

void MainWindow::restoreSurprise() {
    if (!m_surpriseCameraState) return;
    try {
        m_facade->execute(std::make_shared<RestoreCameraStateCommand>(*m_surpriseCameraState));
        m_viewport->setEffect(nullptr);
        m_surpriseCameraState.reset();
        m_tabs->setEnabled(true);
        m_bodySelector->setEnabled(true);
        findChild<QToolButton*>("newBodyButton")->setEnabled(true);
        menuBar()->setEnabled(true);
        m_surpriseButton->setText("Сюрприз!");
        syncCameraFields();
        m_frameTimer.restart();
    } catch (const std::exception& error) { reportError(error); }
}

Point MainWindow::getStarCenter() const { return Point{}; }
void MainWindow::syncPlanetOrbitCenters(const Point&) { ManagerProvider::getSceneManager()->advanceOrbits(0); }

void MainWindow::onStarParamsChanged() {
    Material material;
    auto manager = ManagerProvider::getSceneManager();
    if (manager->getObject(0)) material = manager->getBodyParameters(0).material;
    else {
        material.setR(m_currentLightColor.redF());
        material.setG(m_currentLightColor.greenF());
        material.setB(m_currentLightColor.blueF());
    }
    material.setIsStar(true);
    if (ManagerProvider::getSceneManager()->getObject(0))
        m_facade->execute(std::make_shared<UpdateCelestialBodyCommand>(0, m_starRadiusBox->value(), Point{}, material));
    else
        m_facade->execute(std::make_shared<AddCelestialBodyCommand>("Центральная звезда", m_starRadiusBox->value(), Point{}, material));
    if (!manager->getLightSource()) onLightParamsChanged();
    m_viewport->update();
}

void MainWindow::onLightParamsChanged() {
    const std::vector<float> color{float(m_currentLightColor.redF()), float(m_currentLightColor.greenF()),
                                  float(m_currentLightColor.blueF()), float(m_lightIntensityBox->value())};
    if (ManagerProvider::getSceneManager()->getLightSource())
        m_facade->execute(std::make_shared<UpdateLightCommand>(Point{}, color));
    else
        m_facade->execute(std::make_shared<AddLightCommand>(Point{}, color));
    m_viewport->update();
}

void MainWindow::updatePeriod() {
    OrbitParameters orbit;
    orbit.semiMajorAxis = m_planetOrbitRadiusBox->value();
    orbit.keplerConstant = m_keplerBox->value();
    m_planetOrbitSpeedBox->setValue(orbit.period());
    if (m_bodySelector->currentData().toULongLong() == 0) m_planetOrbitSpeedBox->setValue(0);
}

void MainWindow::refreshBodies(size_t selected) {
    QSignalBlocker blocker(m_bodySelector);
    m_bodySelector->clear();
    m_bodySelector->addItem("Новая планета…", QVariant::fromValue<qulonglong>(newBodyId));
    m_bodySelector->addItem("Центральная звезда", QVariant::fromValue<qulonglong>(0));
    auto manager = ManagerProvider::getSceneManager();
    m_planetIds.clear();
    for (const auto& [id, object] : manager->getObjects()) {
        if (id == 0 || !object->isVisible()) continue;
        m_planetIds.push_back(id);
        m_bodySelector->addItem(QString::fromStdString(manager->getObjectName(id)), QVariant::fromValue<qulonglong>(id));
    }
    m_bodyTree->clear();
    auto* root = new QTreeWidgetItem(m_bodyTree, {"Центральная звезда"});
    root->setData(0, Qt::UserRole, QVariant::fromValue<qulonglong>(0));
    std::function<void(size_t, QTreeWidgetItem*)> populate = [&](size_t parent, QTreeWidgetItem* item) {
        for (size_t id : m_planetIds) {
            if (manager->getParent(id) != parent) continue;
            auto* child = new QTreeWidgetItem(item, {QString::fromStdString(manager->getObjectName(id))});
            child->setData(0, Qt::UserRole, QVariant::fromValue<qulonglong>(id));
            populate(id, child);
        }
    };
    populate(0, root);
    m_bodyTree->expandAll();
    m_planetCountLabel->setText(QString("Планет и спутников: %1").arg(m_planetIds.size()));
    const int index = m_bodySelector->findData(QVariant::fromValue<qulonglong>(selected));
    m_bodySelector->setCurrentIndex(std::max(0, index));
    loadSelectedBody();
}

void MainWindow::loadSelectedBody() {
    if (m_loading) return;
    m_loading = true;
    auto manager = ManagerProvider::getSceneManager();
    const size_t id = m_bodySelector->currentData().toULongLong();
    m_facade->execute(std::make_shared<SelectBodyCommand>(id));
    m_parentSelector->clear();
    m_detailSelector->clear();
    for (int slices : {16, 32, 64, 128})
        m_detailSelector->addItem(QString("%1 × %2").arg(slices).arg(slices / 2), QSize(slices, slices / 2));
    m_detailSelector->setCurrentIndex(1);
    m_detailSelector->setEnabled(true);
    m_parentSelector->addItem("Центральная звезда", QVariant::fromValue<qulonglong>(0));
    for (size_t candidate : m_planetIds) {
        if (candidate == id || manager->isDescendant(candidate, id)) continue;
        m_parentSelector->addItem(QString::fromStdString(manager->getObjectName(candidate)), QVariant::fromValue<qulonglong>(candidate));
    }
    if (id != newBodyId) {
        const auto parameters = manager->getBodyParameters(id);
        const QSize resolution(int(parameters.slices), int(parameters.stacks));
        int detailIndex = m_detailSelector->findData(resolution);
        if (detailIndex < 0) {
            m_detailSelector->addItem(QString("%1 × %2 (текущая)").arg(resolution.width()).arg(resolution.height()), resolution);
            detailIndex = m_detailSelector->count() - 1;
        }
        m_detailSelector->setCurrentIndex(detailIndex);
        m_detailSelector->setEnabled(parameters.geometryType == 0);
        m_planetRadiusBox->setValue(parameters.radius);
        m_planetOrbitRadiusBox->setValue(parameters.orbit.semiMajorAxis);
        m_eccentricityBox->setValue(parameters.orbit.eccentricity);
        m_inclinationBox->setValue(parameters.orbit.inclination / radians);
        m_nodeBox->setValue(parameters.orbit.ascendingNode / radians);
        m_periapsisBox->setValue(parameters.orbit.periapsis / radians);
        m_planetOrbitAngleBox->setValue(parameters.orbit.meanAnomaly / radians);
        m_spinBox->setValue(parameters.spinSpeed / radians);
        m_tiltBox->setValue(parameters.axialTilt / radians);
        m_matAmbientBox->setValue(parameters.material.ambient());
        m_matDiffuseBox->setValue(parameters.material.diffuse());
        m_matSpecularBox->setValue(parameters.material.specular());
        m_shininessBox->setValue(parameters.material.shininess());
        m_surfaceSelector->setCurrentIndex(parameters.material.surfaceType());
        m_currentPlanetColor = QColor::fromRgbF(parameters.material.r(), parameters.material.g(), parameters.material.b());
        m_parentSelector->setCurrentIndex(std::max(0, m_parentSelector->findData(QVariant::fromValue<qulonglong>(manager->getParent(id)))));
        updatePlanetColorButton();
    } else {
        m_planetRadiusBox->setValue(2);
        m_planetOrbitRadiusBox->setValue(20);
        m_planetOrbitAngleBox->setValue(0);
        m_eccentricityBox->setValue(0.2);
        m_inclinationBox->setValue(0);
        m_nodeBox->setValue(0);
        m_periapsisBox->setValue(0);
        m_spinBox->setValue(20);
        m_tiltBox->setValue(10);
        m_matAmbientBox->setValue(0.3);
        m_matDiffuseBox->setValue(0.8);
        m_matSpecularBox->setValue(0.35);
        m_shininessBox->setValue(40);
        m_surfaceSelector->setCurrentIndex(0);
        m_currentPlanetColor = QColor(70, 140, 220);
        updatePlanetColorButton();
    }
    for (auto* box : {m_planetOrbitRadiusBox, m_planetOrbitAngleBox, m_eccentricityBox,
                      m_inclinationBox, m_nodeBox, m_periapsisBox, m_spinBox, m_tiltBox})
        box->setEnabled(id != 0);
    m_parentSelector->setEnabled(id != 0);
    m_removePlanetBtn->setEnabled(id != 0 && id != newBodyId);
    m_addPlanetBtn->setVisible(id == newBodyId);
    m_removePlanetBtn->setVisible(id != 0 && id != newBodyId);
    findChild<QPushButton*>("applyBodyButton")->setVisible(id != newBodyId);
    if (auto* form = qobject_cast<QFormLayout*>(m_planetRadiusBox->parentWidget()->layout())) {
        for (auto* widget : {static_cast<QWidget*>(m_parentSelector), static_cast<QWidget*>(m_surfaceSelector),
                             static_cast<QWidget*>(m_planetOrbitRadiusBox), static_cast<QWidget*>(m_eccentricityBox)})
            form->setRowVisible(widget, id != 0);
    }
    findChild<QToolButton*>("orbitSettingsToggle")->parentWidget()->setVisible(id != 0);
    updatePeriod();
    m_loading = false;
    m_loadedValues.clear();
    for (auto* box : {m_planetRadiusBox, m_planetOrbitRadiusBox, m_planetOrbitAngleBox, m_eccentricityBox,
                      m_inclinationBox, m_nodeBox, m_periapsisBox, m_spinBox, m_tiltBox,
                      m_matAmbientBox, m_matDiffuseBox, m_matSpecularBox, m_shininessBox})
        m_loadedValues[box] = box->value();
    m_loadedColor = m_currentPlanetColor;
    if (m_followCheck->isChecked()) {
        m_facade->execute(std::make_shared<TrackBodyCommand>(id != newBodyId ? std::optional<size_t>(id) : std::nullopt));
        syncCameraFields();
    }
    m_viewport->update();
}

BodyParameters MainWindow::editorParameters(const BodyParameters& original, bool creating) const {
    auto parameters = original;
    if (creating || original.geometryType == 0) {
        const auto resolution = m_detailSelector->currentData().toSize();
        parameters.geometryType = 0;
        parameters.slices = size_t(resolution.width());
        parameters.stacks = size_t(resolution.height());
    }
    auto changed = [&](QDoubleSpinBox* box) {
        auto found = m_loadedValues.find(box);
        return creating || found == m_loadedValues.end() || found->second != box->value();
    };
    if (changed(m_planetRadiusBox)) parameters.radius = m_planetRadiusBox->value();
    if (changed(m_planetOrbitRadiusBox)) parameters.orbit.semiMajorAxis = m_planetOrbitRadiusBox->value();
    if (changed(m_eccentricityBox)) parameters.orbit.eccentricity = m_eccentricityBox->value();
    if (changed(m_inclinationBox)) parameters.orbit.inclination = m_inclinationBox->value() * radians;
    if (changed(m_nodeBox)) parameters.orbit.ascendingNode = m_nodeBox->value() * radians;
    if (changed(m_periapsisBox)) parameters.orbit.periapsis = m_periapsisBox->value() * radians;
    if (changed(m_planetOrbitAngleBox)) parameters.orbit.meanAnomaly = m_planetOrbitAngleBox->value() * radians;
    if (changed(m_spinBox)) parameters.spinSpeed = m_spinBox->value() * radians;
    if (changed(m_tiltBox)) parameters.axialTilt = m_tiltBox->value() * radians;
    if (creating || m_currentPlanetColor != m_loadedColor) {
        parameters.material.setR(m_currentPlanetColor.redF());
        parameters.material.setG(m_currentPlanetColor.greenF());
        parameters.material.setB(m_currentPlanetColor.blueF());
    }
    if (changed(m_matAmbientBox)) parameters.material.setAmbient(m_matAmbientBox->value());
    if (changed(m_matDiffuseBox)) parameters.material.setDiffuse(m_matDiffuseBox->value());
    if (changed(m_matSpecularBox)) parameters.material.setSpecular(m_matSpecularBox->value());
    if (changed(m_shininessBox)) parameters.material.setShininess(m_shininessBox->value());
    parameters.material.setSurfaceType(m_surfaceSelector->currentIndex());
    return parameters;
}

void MainWindow::applySelectedBody() {
    const size_t id = m_bodySelector->currentData().toULongLong();
    if (id == newBodyId) return;
    try {
        auto manager = ManagerProvider::getSceneManager();
        const auto parameters = editorParameters(manager->getBodyParameters(id), false);
        m_facade->execute(std::make_shared<ConfigureBodyCommand>(id, parameters, m_parentSelector->currentData().toULongLong()));
        if (id == 0) {
            QSignalBlocker blocker(m_starRadiusBox);
            m_starRadiusBox->setValue(parameters.radius);
        }
        refreshBodies(id);
        m_viewport->update();
    } catch (const std::exception& error) { reportError(error); }
}

void MainWindow::onAddPlanetPressed() {
    size_t added = newBodyId;
    try {
        auto manager = ManagerProvider::getSceneManager();
        const auto parameters = editorParameters(BodyParameters{}, true);
        parameters.orbit.validate();
        const size_t parent = m_parentSelector->currentData().toULongLong();
        manager->setSphereFactory(std::make_shared<ParametricSphereFactory>(parameters.slices, parameters.stacks));
        auto command = std::make_shared<AddPlanetCommand>(
            "Планета " + std::to_string(++m_bodySerial), parameters.radius, Point{},
            parameters.orbit.semiMajorAxis, parameters.orbit.meanAnomaly / radians, 0, parameters.material);
        m_facade->execute(command);
        added = command->getAssignedId();
        m_facade->execute(std::make_shared<ConfigureBodyCommand>(added, parameters, parent));
        refreshBodies(added);
        m_tabs->setCurrentIndex(1);
    } catch (const std::exception& error) {
        if (added != newBodyId) m_facade->execute(std::make_shared<RemoveCelestialBodyCommand>(added));
        reportError(error);
    }
}

void MainWindow::onRemovePlanetPressed() {
    const size_t id = m_bodySelector->currentData().toULongLong();
    if (id == 0 || id == newBodyId) return;
    m_facade->execute(std::make_shared<RemoveCelestialBodyCommand>(id));
    m_facade->execute(std::make_shared<UpdateTrackingCommand>());
    syncCameraFields();
    refreshBodies();
    m_viewport->update();
}

void MainWindow::onPlanetColorClicked() {
    const QColor color = QColorDialog::getColor(m_currentPlanetColor, this, "Цвет поверхности");
    if (color.isValid()) { m_currentPlanetColor = color; updatePlanetColorButton(); }
}

void MainWindow::onLightColorChanged() {
    const QColor color = QColorDialog::getColor(m_currentLightColor, this, "Цвет источника света");
    if (color.isValid()) { m_currentLightColor = color; updateLightColorButton(); onLightParamsChanged(); }
}

void MainWindow::updatePlanetColorButton() {
    m_planetColorButton->setStyleSheet(QString("background-color: %1;").arg(m_currentPlanetColor.name()));
}
void MainWindow::updateLightColorButton() {
    m_lightColorPickerBtn->setStyleSheet(QString("background-color: %1;").arg(m_currentLightColor.name()));
}
void MainWindow::onCameraResetPressed() {
    m_facade->execute(std::make_shared<FitSystemCommand>());
    syncCameraFields();
    m_viewport->update();
}
void MainWindow::syncCameraFields() {
    auto camera = ManagerProvider::getCameraManager()->getActiveCamera();
    if (!camera) return;
    const auto position = camera->getPosition();
    const auto target = camera->getTarget();
    const double positions[]{position.getX(), position.getY(), position.getZ()};
    const double targets[]{target.getX(), target.getY(), target.getZ()};
    for (int axis = 0; axis < 3; ++axis) {
        m_cameraPosition[axis]->setValue(positions[axis]);
        m_cameraTarget[axis]->setValue(targets[axis]);
    }
    m_cameraFov->setValue(camera->getFov());
    QSignalBlocker blocker(m_followCheck);
    const auto tracked = ManagerProvider::getCameraManager()->getTrackedBody();
    m_followCheck->setChecked(tracked.has_value());
    m_followCheck->setText(tracked ? "Слежение: " + QString::fromStdString(ManagerProvider::getSceneManager()->getObjectName(*tracked))
                                  : "Следить за телом");
}
void MainWindow::reportError(const std::exception& error) {
    QMessageBox::warning(this, "Не удалось изменить систему", QString::fromUtf8(error.what()));
}

void MainWindow::setupProjectActions() {
    auto* menu = menuBar()->addMenu("Файл");
    auto* open = menu->addAction("Открыть систему…");
    open->setShortcut(QKeySequence::Open);
    open->setObjectName("openProjectAction");
    auto* save = menu->addAction("Сохранить систему");
    save->setShortcut(QKeySequence::Save);
    save->setObjectName("saveProjectAction");
    auto* saveAs = menu->addAction("Сохранить систему как…");
    saveAs->setShortcut(QKeySequence::SaveAs);
    saveAs->setObjectName("saveProjectAsAction");
    connect(open, &QAction::triggered, this, [this] {
        const QString path = QFileDialog::getOpenFileName(this, "Открыть планетную систему", m_projectPath, "Планетная система (*.json)");
        if (path.isEmpty()) return;
        try { loadProject(path); } catch (const std::exception& error) { reportError(error); }
    });
    auto saveSystem = [this](bool choosePath) {
        QString path = m_projectPath;
        if (choosePath || path.isEmpty()) path = QFileDialog::getSaveFileName(this, "Сохранить планетную систему", path.isEmpty() ? "system.json" : path, "Планетная система (*.json)");
        if (path.isEmpty()) return;
        if (QFileInfo(path).suffix().isEmpty()) path += ".json";
        try { saveProject(path); } catch (const std::exception& error) { reportError(error); }
    };
    connect(save, &QAction::triggered, this, [saveSystem] { saveSystem(false); });
    connect(saveAs, &QAction::triggered, this, [saveSystem] { saveSystem(true); });
}

void MainWindow::saveProject(const QString& path) {
    if (m_surpriseCameraState) throw std::logic_error("Сначала верните систему из режима сюрприза");
    const ProjectSettings settings{m_simulationTime, m_timeScaleBox->value(), m_paused,
        m_showOrbitsCheck->isChecked(), m_bodySelector->currentData().toULongLong()};
    m_facade->execute(std::make_shared<SaveProjectCommand>(path, settings));
    m_projectPath = path;
    setWindowTitle("Конструктор планетных систем — " + QFileInfo(path).fileName());
    statusBar()->showMessage("Система сохранена", 4000);
}

void MainWindow::loadProject(const QString& path) {
    if (m_surpriseCameraState) throw std::logic_error("Сначала верните систему из режима сюрприза");
    auto command = std::make_shared<LoadProjectCommand>(path);
    m_facade->execute(command);
    const auto settings = command->getSettings();
    auto scene = ManagerProvider::getSceneManager();
    auto cameras = ManagerProvider::getCameraManager();
    {
        QSignalBlocker starBlocker(m_starRadiusBox), lightBlocker(m_lightIntensityBox), keplerBlocker(m_keplerBox),
            orbitBlocker(m_showOrbitsCheck), followBlocker(m_followCheck), cameraBlocker(m_cameraSelector);
        m_starRadiusBox->setValue(scene->getBodyParameters(0).radius);
        m_keplerBox->setValue(scene->getKeplerConstant());
        const auto light = scene->getLightSource()->getColor();
        m_currentLightColor = QColor::fromRgbF(light[0], light[1], light[2]);
        m_lightIntensityBox->setValue(light[3]);
        m_followCheck->setChecked(false);
        m_showOrbitsCheck->setChecked(settings.showOrbits);
        m_cameraSelector->clear();
        for (const auto& [id, camera] : cameras->getCameras())
            m_cameraSelector->addItem(QString("Камера %1").arg(m_cameraSelector->count() + 1), QVariant::fromValue<qulonglong>(id));
        m_cameraSelector->setCurrentIndex(m_cameraSelector->findData(QVariant::fromValue<qulonglong>(cameras->getActiveCameraId())));
    }
    m_facade->execute(std::make_shared<SetOrbitVisibilityCommand>(settings.showOrbits));
    m_timeScaleBox->setValue(settings.timeScale);
    m_simulationTime = settings.simulationTime;
    m_paused = settings.paused;
    m_pauseButton->setText(m_paused ? "Продолжить" : "Пауза");
    m_bodySerial = 0;
    for (const auto& [id, object] : scene->getObjects()) m_bodySerial = std::max(m_bodySerial, id);
    refreshBodies(settings.selectedBody);
    syncCameraFields();
    updateLightColorButton();
    m_frameTimer.restart();
    m_projectPath = path;
    setWindowTitle("Конструктор планетных систем — " + QFileInfo(path).fileName());
    statusBar()->showMessage("Система загружена", 4000);
    m_viewport->update();
}

void MainWindow::loadDemo() {
    if (!m_planetIds.empty()) {
        m_tabs->setCurrentIndex(1);
        return;
    }
    auto manager = ManagerProvider::getSceneManager();
    auto add = [&](const std::string& name, double radius, double axis, double eccentricity,
                   double anomaly, double inclination, const QColor& color, int type, size_t parent) {
        Material material(color.redF(), color.greenF(), color.blueF(), 0.35, 0.85, 0.25);
        material.setSurfaceType(type);
        auto command = std::make_shared<AddPlanetCommand>(name, radius, Point{}, axis, 0, 0, material);
        m_facade->execute(command);
        auto parameters = manager->getBodyParameters(command->getAssignedId());
        parameters.orbit.eccentricity = eccentricity;
        parameters.orbit.meanAnomaly = anomaly * radians;
        parameters.orbit.inclination = inclination * radians;
        parameters.orbit.periapsis = 25 * radians;
        m_facade->execute(std::make_shared<ConfigureBodyCommand>(command->getAssignedId(), parameters, parent));
        return command->getAssignedId();
    };
    add("Каменистая планета", 1.8, 14, 0.3, 10, 8, QColor(205, 100, 65), 0, 0);
    const size_t earth = add("Голубая планета", 2.5, 23, 0.12, 105, 0, QColor(60, 140, 225), 0, 0);
    add("Спутник голубой планеты", 0.7, 5, 0.15, 40, 20, QColor(170, 180, 195), 2, earth);
    add("Газовый гигант", 4, 36, 0.22, -60, 15, QColor(220, 170, 110), 1, 0);
    add("Ледяная планета", 2.2, 48, 0.35, 165, 30, QColor(135, 215, 230), 2, 0);
    refreshBodies(earth);
    m_facade->execute(std::make_shared<SetActiveCameraDetailsCommand>(Point(0, -105, 80), Point{}, 60));
    syncCameraFields();
    m_viewport->update();
}
