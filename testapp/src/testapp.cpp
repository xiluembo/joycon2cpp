#pragma comment(lib, "setupapi.lib")
#include <iostream>
#include <vector>
#include <algorithm>
#include <cctype>
#include <thread>
#include <mutex>
#include <atomic>
#include <condition_variable>
#include <memory>
#include "JoyConDecoder.h"
#include <Windows.h>

#include <ViGEm/Client.h>
#include <ViGEm/Common.h>

#include <simpleble/Adapter.h>
#include <simpleble/Peripheral.h>
#include <simpleble/Service.h>

constexpr uint16_t JOYCON_MANUFACTURER_ID = 1363; // Nintendo
const std::vector<uint8_t> JOYCON_MANUFACTURER_PREFIX = { 0x01, 0x00, 0x03, 0x7E };
const char* INPUT_REPORT_UUID = "ab7de9be-89fe-49ad-828f-118f09df7fd2";
const char* WRITE_COMMAND_UUID = "649d4ac9-8eb7-4e6c-af44-1ea54fe5f005";

PVIGEM_CLIENT vigem_client = nullptr;

void InitializeViGEm()
{
    if (vigem_client != nullptr)
        return;

    vigem_client = vigem_alloc();
    if (vigem_client == nullptr)
    {
        std::wcerr << L"Failed to allocate ViGEm client.\n";
        exit(1);
    }

    auto ret = vigem_connect(vigem_client);
    if (!VIGEM_SUCCESS(ret))
    {
        std::wcerr << L"Failed to connect to ViGEm bus: 0x" << std::hex << ret << L"\n";
        exit(1);
    }

    std::wcout << L"ViGEm client initialized and connected.\n";
}

void PrintRawNotification(const std::vector<uint8_t>& buffer)
{
    std::cout << "[Raw Notification] ";
    for (auto b : buffer) {
        printf("%02X ", b);
    }
    std::cout << std::endl;
}

void SendCustomCommands(SimpleBLE::Peripheral& peripheral,
                        const std::string& write_service_uuid,
                        const std::string& write_char_uuid)
{
    std::vector<std::vector<uint8_t>> commands = {
        { 0x0c, 0x91, 0x01, 0x02, 0x00, 0x04, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00 },
        { 0x0c, 0x91, 0x01, 0x04, 0x00, 0x04, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00 }
    };

    for (const auto& cmd : commands)
    {
        try {
            peripheral.write_command(write_service_uuid, write_char_uuid, cmd);
            std::wcout << L"Command sent successfully.\n";
        } catch (const std::exception&) {
            std::wcout << L"Failed to send command.\n";
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
}

struct ConnectedJoyCon {
    SimpleBLE::Peripheral peripheral;
    std::string input_service_uuid;
    std::string input_char_uuid;
    std::string write_service_uuid;
    std::string write_char_uuid;
};

ConnectedJoyCon WaitForJoyCon(const std::wstring& prompt)
{
    std::wcout << prompt << L"\n";

    ConnectedJoyCon cj{};

    auto adapters = SimpleBLE::Adapter::get_adapters();
    if (adapters.empty()) {
        std::wcerr << L"No BLE adapters found.\n";
        exit(1);
    }
    SimpleBLE::Adapter adapter = adapters.front();

    std::mutex mtx;
    std::condition_variable cv;
    bool found = false;

    adapter.set_callback_on_scan_found([&](SimpleBLE::Peripheral peripheral) {
        if (found) return;
        auto md = peripheral.manufacturer_data();
        auto it = md.find(JOYCON_MANUFACTURER_ID);
        if (it != md.end()) {
            const auto& data = it->second;
            if (data.size() >= JOYCON_MANUFACTURER_PREFIX.size() &&
                std::equal(JOYCON_MANUFACTURER_PREFIX.begin(), JOYCON_MANUFACTURER_PREFIX.end(), data.begin())) {
                {
                    std::lock_guard<std::mutex> lk(mtx);
                    found = true;
                    cj.peripheral = peripheral;
                }
                adapter.scan_stop();
                cv.notify_one();
            }
        }
    });

    adapter.scan_start();

    std::wcout << L"Scanning for Joy-Con... (Waiting up to 30 seconds)\n";
    {
        std::unique_lock<std::mutex> lock(mtx);
        if (!cv.wait_for(lock, std::chrono::seconds(30), [&]() { return found; })) {
            adapter.scan_stop();
            std::wcerr << L"Timeout: Joy-Con not found.\n";
            exit(1);
        }
    }

    try {
        cj.peripheral.connect();
    } catch (const std::exception&) {
        std::wcerr << L"Failed to connect to Joy-Con.\n";
        exit(1);
    }

    auto services = cj.peripheral.services();
    for (auto& service : services) {
        auto chs = service.characteristics();
        for (auto& ch : chs) {
            std::string cuuid = ch.uuid();
            // compare lowercase
            auto tolower_str = [](std::string s) {
                std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                return s;
            };
            std::string cu = tolower_str(cuuid);
            if (cu == INPUT_REPORT_UUID) {
                cj.input_service_uuid = service.uuid();
                cj.input_char_uuid = ch.uuid();
            } else if (cu == WRITE_COMMAND_UUID) {
                cj.write_service_uuid = service.uuid();
                cj.write_char_uuid = ch.uuid();
            }
        }
    }

    return cj;
}

enum ControllerType {
    SingleJoyCon = 1,
    DualJoyCon = 2,
    ProController = 3,
    NSOGCController = 4
};

struct PlayerConfig {
    ControllerType controllerType;
    JoyConSide joyconSide;
    JoyConOrientation joyconOrientation;
};

// For single Joy-Con players, store controller + JoyCon info to keep alive
struct SingleJoyConPlayer {
    ConnectedJoyCon joycon;
    PVIGEM_TARGET ds4Controller;
    JoyConSide side;
    JoyConOrientation orientation;
};

// For dual Joy-Con players, store both JoyCons, controller, thread, and running flag
struct DualJoyConPlayer {
    ConnectedJoyCon leftJoyCon;
    ConnectedJoyCon rightJoyCon;
    PVIGEM_TARGET ds4Controller;
    std::atomic<bool> running;
    std::thread updateThread;
};

// For Pro Controller players
struct ProControllerPlayer {
    ConnectedJoyCon controller;
    PVIGEM_TARGET ds4Controller;
};

// Declare the Pro Controller report generator (implement in JoyConDecoder.cpp)
DS4_REPORT_EX GenerateProControllerReport(const std::vector<uint8_t>& buffer);

int main()
{

    int numPlayers;
    std::wcout << L"How many players? ";
    std::wcin >> numPlayers;
    std::wcin.ignore();

    std::vector<PlayerConfig> playerConfigs;

    for (int i = 0; i < numPlayers; ++i) {
        PlayerConfig config{};
        std::wstring line;

        while (true) {
            std::wcout << L"Player " << (i + 1) << L":\n";
            std::wcout << L"  What controller type? (1=Single JoyCon, 2=Dual JoyCon, 3=Pro Controller, 4=NSO GC Controller): ";
            std::getline(std::wcin, line);
            if (line == L"1" || line == L"2" || line == L"3" || line == L"4") {
                config.controllerType = static_cast<ControllerType>(std::stoi(std::string(line.begin(), line.end())));
                break;
            }
            std::wcout << L"Invalid input. Please enter 1, 2, or 3.\n";
        }

        if (config.controllerType == SingleJoyCon) {
            while (true) {
                std::wcout << L"  Which side? (L=Left, R=Right): ";
                std::getline(std::wcin, line);
                if (line == L"L" || line == L"R" || line == L"l" || line == L"r") {
                    config.joyconSide = (line == L"L" || line == L"l") ? JoyConSide::Left : JoyConSide::Right;
                    break;
                }
                std::wcout << L"Invalid input. Please enter L or R.\n";
            }
            while (true) {
                std::wcout << L"  What orientation? (U=Upright, S=Sideways): ";
                std::getline(std::wcin, line);
                if (line == L"U" || line == L"S" || line == L"u" || line == L"s") {
                    config.joyconOrientation = (line == L"S" || line == L"s") ? JoyConOrientation::Sideways : JoyConOrientation::Upright;
                    break;
                }
                std::wcout << L"Invalid input. Please enter U or S.\n";
            }
        }
        else if (config.controllerType == DualJoyCon) {
            config.joyconSide = JoyConSide::Left;
            config.joyconOrientation = JoyConOrientation::Upright;
        }

        playerConfigs.push_back(config);
    }

    InitializeViGEm();

    // Store all players to keep them alive
    std::vector<SingleJoyConPlayer> singlePlayers;
    std::vector<std::unique_ptr<DualJoyConPlayer>> dualPlayers;
    std::vector<ProControllerPlayer> proPlayers;

    for (int i = 0; i < numPlayers; ++i) {
        auto& config = playerConfigs[i];
        std::wcout << L"Player " << (i + 1) << L" setup...\n";

        if (config.controllerType == SingleJoyCon) {
            std::wstring sideStr = (config.joyconSide == JoyConSide::Left) ? L"Left" : L"Right";
            std::wcout << L"Please sync your single Joy-Con (" << sideStr << L") now.\n";

            ConnectedJoyCon cj = WaitForJoyCon(L"Waiting for single Joy-Con...");

            PVIGEM_TARGET ds4_controller = vigem_target_ds4_alloc();
            auto ret = vigem_target_add(vigem_client, ds4_controller);
            if (!VIGEM_SUCCESS(ret))
            {
                std::wcerr << L"Failed to add DS4 controller target: 0x" << std::hex << ret << L"\n";
                exit(1);
            }

            singlePlayers.push_back({ cj, ds4_controller, config.joyconSide, config.joyconOrientation });
            auto& player = singlePlayers.back();

            try {
                player.joycon.peripheral.notify(
                    player.joycon.input_service_uuid,
                    player.joycon.input_char_uuid,
                    [joyconSide = player.side, joyconOrientation = player.orientation, &player](SimpleBLE::ByteArray bytes) {
                        std::vector<uint8_t> buffer(bytes.begin(), bytes.end());
                        DS4_REPORT_EX report = GenerateDS4Report(buffer, joyconSide, joyconOrientation);
                        auto ret = vigem_target_ds4_update_ex(vigem_client, player.ds4Controller, report);
                        if (!VIGEM_SUCCESS(ret)) {
                            std::wcerr << L"Failed to update DS4 EX report: 0x" << std::hex << ret << L"\n";
                        }
                    }
                );
                std::wcout << L"Notifications enabled.\n";
            } catch (const std::exception&) {
                std::wcout << L"Failed to enable notifications.\n";
            }

            if (!player.joycon.write_char_uuid.empty())
                SendCustomCommands(player.joycon.peripheral, player.joycon.write_service_uuid, player.joycon.write_char_uuid);

            std::wcout << L"Press Enter to continue...\n";
            std::wstring dummy;
            std::getline(std::wcin, dummy);
        }
        else if (config.controllerType == DualJoyCon) {
            std::wcout << L"Please sync your RIGHT Joy-Con now.\n";
            ConnectedJoyCon rightJoyCon = WaitForJoyCon(L"Waiting for RIGHT Joy-Con...");
            if (!rightJoyCon.write_char_uuid.empty())
                SendCustomCommands(rightJoyCon.peripheral, rightJoyCon.write_service_uuid, rightJoyCon.write_char_uuid);

            std::wcout << L"Please sync your LEFT Joy-Con now.\n";
            ConnectedJoyCon leftJoyCon = WaitForJoyCon(L"Waiting for LEFT Joy-Con...");
            if (!leftJoyCon.write_char_uuid.empty())
                SendCustomCommands(leftJoyCon.peripheral, leftJoyCon.write_service_uuid, leftJoyCon.write_char_uuid);

            PVIGEM_TARGET ds4Controller = vigem_target_ds4_alloc();
            auto ret = vigem_target_add(vigem_client, ds4Controller);
            if (!VIGEM_SUCCESS(ret))
            {
                std::wcerr << L"Failed to add DS4 controller target: 0x" << std::hex << ret << L"\n";
                exit(1);
            }

            auto dualPlayer = std::make_unique<DualJoyConPlayer>();
            dualPlayer->leftJoyCon = leftJoyCon;
            dualPlayer->rightJoyCon = rightJoyCon;
            dualPlayer->ds4Controller = ds4Controller;
            dualPlayer->running.store(true);

            std::atomic<std::shared_ptr<std::vector<uint8_t>>> leftBufferAtomic{ std::make_shared<std::vector<uint8_t>>() };
            std::atomic<std::shared_ptr<std::vector<uint8_t>>> rightBufferAtomic{ std::make_shared<std::vector<uint8_t>>() };

            try {
                dualPlayer->leftJoyCon.peripheral.notify(
                    dualPlayer->leftJoyCon.input_service_uuid,
                    dualPlayer->leftJoyCon.input_char_uuid,
                    [&leftBufferAtomic](SimpleBLE::ByteArray bytes) {
                        auto buf = std::make_shared<std::vector<uint8_t>>(bytes.begin(), bytes.end());
                        leftBufferAtomic.store(buf, std::memory_order_release);
                    }
                );
                std::wcout << L"LEFT Joy-Con notifications enabled.\n";
            } catch (const std::exception&) {
                std::wcout << L"Failed to enable LEFT Joy-Con notifications.\n";
            }

            try {
                dualPlayer->rightJoyCon.peripheral.notify(
                    dualPlayer->rightJoyCon.input_service_uuid,
                    dualPlayer->rightJoyCon.input_char_uuid,
                    [&rightBufferAtomic](SimpleBLE::ByteArray bytes) {
                        auto buf = std::make_shared<std::vector<uint8_t>>(bytes.begin(), bytes.end());
                        rightBufferAtomic.store(buf, std::memory_order_release);
                    }
                );
                std::wcout << L"RIGHT Joy-Con notifications enabled.\n";
            } catch (const std::exception&) {
                std::wcout << L"Failed to enable RIGHT Joy-Con notifications.\n";
            }

            dualPlayer->updateThread = std::thread([dualPlayerPtr = dualPlayer.get(), &leftBufferAtomic, &rightBufferAtomic]()
                {
                    while (dualPlayerPtr->running.load(std::memory_order_acquire))
                    {
                        auto leftBuf = leftBufferAtomic.load(std::memory_order_acquire);
                        auto rightBuf = rightBufferAtomic.load(std::memory_order_acquire);

                        if (leftBuf->empty() || rightBuf->empty())
                        {
                            std::this_thread::sleep_for(std::chrono::milliseconds(5));
                            continue;
                        }

                        DS4_REPORT_EX report = GenerateDualJoyConDS4Report(*leftBuf, *rightBuf);

                        auto ret = vigem_target_ds4_update_ex(vigem_client, dualPlayerPtr->ds4Controller, report);
                        if (!VIGEM_SUCCESS(ret))
                        {
                            std::wcerr << L"Failed to update DS4 report: 0x" << std::hex << ret << L"\n";
                        }

                        std::this_thread::sleep_for(std::chrono::milliseconds(16)); // ~60Hz
                    }
                });

            dualPlayers.push_back(std::move(dualPlayer));

            std::wcout << L"Dual Joy-Cons connected and configured. Press Enter to continue...\n";
            std::wstring dummy;
            std::getline(std::wcin, dummy);
        }
        else if (config.controllerType == ProController) {
            std::wcout << L"Please sync your Pro Controller now.\n";

            ConnectedJoyCon proController = WaitForJoyCon(L"Waiting for Pro Controller...");

            PVIGEM_TARGET ds4_controller = vigem_target_ds4_alloc();
            auto ret = vigem_target_add(vigem_client, ds4_controller);
            if (!VIGEM_SUCCESS(ret))
            {
                std::wcerr << L"Failed to add DS4 controller target: 0x" << std::hex << ret << L"\n";
                exit(1);
            }

            try {
                proController.peripheral.notify(
                    proController.input_service_uuid,
                    proController.input_char_uuid,
                    [ds4_controller](SimpleBLE::ByteArray bytes) mutable {
                        std::vector<uint8_t> buffer(bytes.begin(), bytes.end());
                        DS4_REPORT_EX report = GenerateProControllerReport(buffer);
                        auto ret = vigem_target_ds4_update_ex(vigem_client, ds4_controller, report);
                        if (!VIGEM_SUCCESS(ret)) {
                            std::wcerr << L"Failed to update DS4 EX report: 0x" << std::hex << ret << L"\n";
                        }
                    }
                );
                std::wcout << L"Pro Controller notifications enabled.\n";
            } catch (const std::exception&) {
                std::wcout << L"Failed to enable Pro Controller notifications.\n";
            }

            if (!proController.write_char_uuid.empty())
                SendCustomCommands(proController.peripheral, proController.write_service_uuid, proController.write_char_uuid);

            std::wcout << L"Press Enter to continue...\n";
            std::wstring dummy;
            std::getline(std::wcin, dummy);

            proPlayers.push_back({ proController, ds4_controller });
        }
        else if (config.controllerType == NSOGCController) {
            std::wcout << L"Please sync your NSO GameCube Controller now.\n";

            ConnectedJoyCon gcController = WaitForJoyCon(L"Waiting for NSO GC Controller...");

            PVIGEM_TARGET ds4_controller = vigem_target_ds4_alloc();
            auto ret = vigem_target_add(vigem_client, ds4_controller);
            if (!VIGEM_SUCCESS(ret)) {
                std::wcerr << L"Failed to add DS4 controller target: 0x" << std::hex << ret << L"\n";
                exit(1);
            }

            try {
                gcController.peripheral.notify(
                    gcController.input_service_uuid,
                    gcController.input_char_uuid,
                    [ds4_controller](SimpleBLE::ByteArray bytes) mutable {
                        std::vector<uint8_t> buffer(bytes.begin(), bytes.end());
                        DS4_REPORT_EX report = GenerateNSOGCReport(buffer);
                auto ret = vigem_target_ds4_update_ex(vigem_client, ds4_controller, report);
                        if (!VIGEM_SUCCESS(ret)) {
                            std::wcerr << L"Failed to update DS4 EX report: 0x" << std::hex << ret << L"\n";
                        }
                    }
                );
                std::wcout << L"NSO GC Controller notifications enabled.\n";
            } catch (const std::exception&) {
                std::wcout << L"Failed to enable NSO GC Controller notifications.\n";
            }

            if (!gcController.write_char_uuid.empty())
                SendCustomCommands(gcController.peripheral, gcController.write_service_uuid, gcController.write_char_uuid); // Optional

            std::wcout << L"Press Enter to continue...\n";
            std::wstring dummy;
            std::getline(std::wcin, dummy);

            proPlayers.push_back({ gcController, ds4_controller }); // reuse ProControllerPlayer struct
}
    }

    std::wcout << L"All players connected. Press Enter to exit...\n";
    std::wstring dummy;
    std::getline(std::wcin, dummy);

    // Clean up dual player threads & free controllers
    for (auto& dp : dualPlayers)
    {
        dp->running.store(false);
        if (dp->updateThread.joinable())
            dp->updateThread.join();

        vigem_target_remove(vigem_client, dp->ds4Controller);
        vigem_target_free(dp->ds4Controller);
    }

    // Free single players controllers
    for (auto& sp : singlePlayers)
    {
        vigem_target_remove(vigem_client, sp.ds4Controller);
        vigem_target_free(sp.ds4Controller);
    }

    // Free Pro Controllers
    for (auto& pp : proPlayers)
    {
        vigem_target_remove(vigem_client, pp.ds4Controller);
        vigem_target_free(pp.ds4Controller);
    }

    if (vigem_client)
    {
        vigem_disconnect(vigem_client);
        vigem_free(vigem_client);
        vigem_client = nullptr;
    }

    return 0;
}
