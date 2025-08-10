#pragma once

#include <QMainWindow>
#include <QPushButton>
#include <QTextEdit>
#include <QComboBox>
#include <QLabel>
#include <QSlider>
#include <memory>
#include <vector>

#include <simpleble/Adapter.h>
#include <simpleble/Peripheral.h>

#include <Windows.h>
#include <ViGEm/Client.h>
#include <ViGEm/Common.h>

#include "../JoyConDecoder.h"

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

private slots:
    void onScanClicked();
    void onPairLeft();
    void onPairRight();
    void onCreateDS4();
    void onSensitivityChanged(int value);

private:
    void appendLog(const QString& line);
    void subscribeInput(SimpleBLE::Peripheral& p, bool isLeft);
    void ensureVigem();
    void sendInitCommands(SimpleBLE::Peripheral& p,
                          const std::string& write_service_uuid,
                          const std::string& write_char_uuid);

private:
    QWidget* central;
    QPushButton* btnScan;
    QPushButton* btnPairLeft;
    QPushButton* btnPairRight;
    QPushButton* btnCreateDS4;
    QSlider* sliderSensitivity;
    QLabel* lblSensitivity;
    QTextEdit* log;

    std::vector<SimpleBLE::Adapter> adapters;
    SimpleBLE::Peripheral leftJoycon;
    SimpleBLE::Peripheral rightJoycon;
    SimpleBLE::Peripheral lastFound;

    PVIGEM_CLIENT vigemClient {nullptr};
    PVIGEM_TARGET ds4 {nullptr};
    std::atomic<float> mouseSensitivity {1.0f};
};


