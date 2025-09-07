#include "VirtualGamepad.h"

#include <Windows.h>
#include <ViGEm/Client.h>
#include <atomic>
#include <memory>

class ViGEmGamepad : public VirtualGamepad {
public:
    ViGEmGamepad() : client(nullptr), target(nullptr), active(false) {}
    ~ViGEmGamepad() override { Shutdown(); }

    bool Initialize() override {
        if (active.load()) return true;
        client = vigem_alloc();
        if (!client) return false;
        if (!VIGEM_SUCCESS(vigem_connect(client))) {
            vigem_free(client);
            client = nullptr;
            return false;
        }
        target = vigem_target_ds4_alloc();
        if (!VIGEM_SUCCESS(vigem_target_add(client, target))) {
            vigem_disconnect(client);
            vigem_target_free(target);
            vigem_free(client);
            client = nullptr;
            target = nullptr;
            return false;
        }
        active.store(true);
        return true;
    }

    void Shutdown() override {
        if (target) {
            vigem_target_remove(client, target);
            vigem_target_free(target);
            target = nullptr;
        }
        if (client) {
            vigem_disconnect(client);
            vigem_free(client);
            client = nullptr;
        }
        active.store(false);
    }

    void SendReport(const DS4_REPORT_EX& report) override {
        if (client && target) {
            vigem_target_ds4_update_ex(client, target, report);
        }
    }

    bool IsActive() const override { return active.load(); }

private:
    PVIGEM_CLIENT client;
    PVIGEM_TARGET target;
    std::atomic<bool> active;
};

std::unique_ptr<VirtualGamepad> CreateVirtualGamepad() {
    return std::make_unique<ViGEmGamepad>();
}

