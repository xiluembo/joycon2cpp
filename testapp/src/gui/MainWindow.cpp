#include "MainWindow.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <thread>
#include <chrono>

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    central = new QWidget(this);
    auto* v = new QVBoxLayout();

    auto* h1 = new QHBoxLayout();
    btnScan = new QPushButton("Scan Joy-Con");
    btnPairLeft = new QPushButton("Pair LEFT");
    btnPairRight = new QPushButton("Pair RIGHT");
    btnCreateDS4 = new QPushButton("Create DS4 (ViGEm)");
    h1->addWidget(btnScan);
    h1->addWidget(btnPairLeft);
    h1->addWidget(btnPairRight);
    h1->addWidget(btnCreateDS4);
    v->addLayout(h1);

    auto* h2 = new QHBoxLayout();
    lblSensitivity = new QLabel("Mouse sensitivity: 1.0");
    sliderSensitivity = new QSlider(Qt::Horizontal);
    sliderSensitivity->setRange(1, 500); // 0.01 .. 5.00
    sliderSensitivity->setValue(100);
    h2->addWidget(lblSensitivity);
    h2->addWidget(sliderSensitivity, 1);
    v->addLayout(h2);

    log = new QTextEdit();
    log->setReadOnly(true);
    v->addWidget(log, 1);

    central->setLayout(v);
    setCentralWidget(central);

    connect(btnScan, &QPushButton::clicked, this, &MainWindow::onScanClicked);
    connect(btnPairLeft, &QPushButton::clicked, this, &MainWindow::onPairLeft);
    connect(btnPairRight, &QPushButton::clicked, this, &MainWindow::onPairRight);
    connect(btnCreateDS4, &QPushButton::clicked, this, &MainWindow::onCreateDS4);
    connect(sliderSensitivity, &QSlider::valueChanged, this, &MainWindow::onSensitivityChanged);

    appendLog("Ready.");
}

MainWindow::~MainWindow() {
    if (ds4) {
        vigem_target_remove(vigemClient, ds4);
        vigem_target_free(ds4);
        ds4 = nullptr;
    }
    if (vigemClient) {
        vigem_disconnect(vigemClient);
        vigem_free(vigemClient);
        vigemClient = nullptr;
    }
}

void MainWindow::appendLog(const QString& line) {
    log->append(line);
}

void MainWindow::ensureVigem() {
    if (vigemClient) return;
    vigemClient = vigem_alloc();
    if (!vigemClient) {
        appendLog("Failed to allocate ViGEm client.");
        return;
    }
    auto ret = vigem_connect(vigemClient);
    if (!VIGEM_SUCCESS(ret)) {
        appendLog("Failed to connect to ViGEm bus.");
        return;
    }
    appendLog("ViGEm connected.");
}

void MainWindow::onCreateDS4() {
    ensureVigem();
    if (!vigemClient) return;
    if (ds4) return;
    ds4 = vigem_target_ds4_alloc();
    auto ret = vigem_target_add(vigemClient, ds4);
    if (!VIGEM_SUCCESS(ret)) {
        appendLog("Failed to add DS4 target.");
        return;
    }
    appendLog("DS4 target created.");
}

void MainWindow::onScanClicked() {
    try {
        adapters = SimpleBLE::Adapter::get_adapters();
        if (adapters.empty()) {
            appendLog("No BLE adapters found.");
            return;
        }
        auto& adapter = adapters.front();
        appendLog("Scanning for Joy-Con...");

        adapter.set_callback_on_scan_found([this](SimpleBLE::Peripheral p) {
            auto md = p.manufacturer_data();
            auto it = md.find(1363);
            if (it != md.end()) {
                const auto& data = it->second;
                const std::vector<uint8_t> prefix{ 0x01, 0x00, 0x03, 0x7E };
                if (data.size() >= prefix.size() && std::equal(prefix.begin(), prefix.end(), data.begin())) {
                    lastFound = p;
                    appendLog(QString("Found candidate: ") + QString::fromStdString(p.identifier()));
                }
            }
        });

        adapter.scan_for(5000);
        appendLog("Scan finished.");
    } catch (const std::exception&){
        appendLog("Scan failed.");
    }
}

void MainWindow::subscribeInput(SimpleBLE::Peripheral& p, bool isLeft) {
    try {
        p.connect();
        auto services = p.services();
        std::string input_service, input_char;
        std::string write_service, write_char;
        const std::string INPUT_UUID = "ab7de9be-89fe-49ad-828f-118f09df7fd2";
        const std::string WRITE_UUID = "649d4ac9-8eb7-4e6c-af44-1ea54fe5f005";
        auto tolower_str = [](std::string s){ std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c){ return (char)std::tolower(c);}); return s; };
        for (auto& s : services) {
            for (auto& ch : s.characteristics()) {
                if (tolower_str(ch.uuid()) == INPUT_UUID) {
                    input_service = s.uuid();
                    input_char = ch.uuid();
                } else if (tolower_str(ch.uuid()) == WRITE_UUID) {
                    write_service = s.uuid();
                    write_char = ch.uuid();
                }
            }
        }
        if (input_char.empty()) {
            appendLog("Input characteristic not found.");
            return;
        }
        if (!write_char.empty()) {
            sendInitCommands(p, write_service, write_char);
        }
        appendLog(QString("Subscribing: ") + QString::fromStdString(p.identifier()));
        p.notify(input_service, input_char, [this, isLeft](SimpleBLE::ByteArray bytes){
            if (!ds4) return;
            std::vector<uint8_t> buf(bytes.begin(), bytes.end());
            DS4_REPORT_EX report;
            if (isLeft && !buf.empty()) {
                report = GenerateDS4Report(buf, JoyConSide::Left, JoyConOrientation::Upright);
            } else if (!isLeft && !buf.empty()) {
                report = GenerateDS4Report(buf, JoyConSide::Right, JoyConOrientation::Upright);
            } else {
                return;
            }
            vigem_target_ds4_update_ex(vigemClient, ds4, report);
        });
        appendLog("Notifications enabled.");
    } catch (const std::exception&) {
        appendLog("Subscribe failed.");
    }
}

void MainWindow::onPairLeft() {
    try {
        SimpleBLE::Peripheral target = lastFound.initialized() ? lastFound : SimpleBLE::Peripheral{};
        if (!target.initialized()) {
            appendLog("No candidate from scan to pair LEFT.");
            return;
        }
        leftJoycon = target;
        subscribeInput(leftJoycon, true);
        appendLog("LEFT paired and subscribed.");
    } catch (...) {
        appendLog("Pair LEFT failed.");
    }
}

void MainWindow::onPairRight() {
    try {
        SimpleBLE::Peripheral target = lastFound.initialized() ? lastFound : SimpleBLE::Peripheral{};
        if (!target.initialized()) {
            appendLog("No candidate from scan to pair RIGHT.");
            return;
        }
        rightJoycon = target;
        subscribeInput(rightJoycon, false);
        appendLog("RIGHT paired and subscribed.");
    } catch (...) {
        appendLog("Pair RIGHT failed.");
    }
}

void MainWindow::sendInitCommands(SimpleBLE::Peripheral& p,
                                  const std::string& write_service_uuid,
                                  const std::string& write_char_uuid)
{
    // Mirror of SendCustomCommands from console version
    std::vector<std::vector<uint8_t>> commands = {
        { 0x0c, 0x91, 0x01, 0x02, 0x00, 0x04, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00 },
        { 0x0c, 0x91, 0x01, 0x04, 0x00, 0x04, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00 }
    };
    for (const auto& cmd : commands) {
        try { p.write_command(write_service_uuid, write_char_uuid, cmd); } catch(...) {}
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
}

void MainWindow::onSensitivityChanged(int value) {
    mouseSensitivity.store(value / 100.0f);
    lblSensitivity->setText(QString("Mouse sensitivity: %1").arg(mouseSensitivity.load()));
}


