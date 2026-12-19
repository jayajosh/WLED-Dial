#include "library.h"

#include <LittleFS.h>
#include <esp_partition.h>
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstring>
#include <mutex>
#include <sys/stat.h>

namespace library {
namespace {
constexpr char path[] = "/all-lights.json", stage[] = "/all-lights.tmp";
enum class State { Unknown, Blank, Mounted };
State state = State::Unknown;

std::mutex catalogLock;
std::shared_ptr<const Catalog> active;
dial::Presets pendingMenu;
std::atomic<bool> changed{false};

void publish(std::shared_ptr<const Catalog> catalog, dial::Presets menu) {
    std::lock_guard<std::mutex> lock(catalogLock);
    active.swap(catalog);
    pendingMenu.swap(menu);
    changed = true;
}

// Only the HTTP server task accesses the library. The standard 16 MB layout
// already reserves a data partition. Never format an unrecognised filesystem.
bool mount(bool writing) {
    if (state == State::Mounted) return true;
    if (state == State::Unknown) {
        auto *part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
                                               ESP_PARTITION_SUBTYPE_DATA_SPIFFS, "spiffs");
        if (!part) return false;
        uint8_t buffer[1024];
        for (size_t pos = 0; pos < part->size; pos += sizeof(buffer)) {
            if (esp_partition_read(part, pos, buffer, sizeof(buffer)) != ESP_OK) return false;
            for (uint8_t value : buffer) {
                if (value == 0xff) continue;
                if (!LittleFS.begin(false)) return false;
                state = State::Mounted;
                return true;
            }
        }
        state = State::Blank;
    }
    if (!writing) return true;
    state = State::Unknown;
    if (!LittleFS.begin(true)) return false; // only a verified erased partition, on first save
    state = State::Mounted;
    return true;
}
}

void initialise() {
    std::string stored;
    auto catalog = std::make_shared<Catalog>();
    dial::Presets menu;
    if (load(stored) && catalog->decode(stored, menu)) publish(catalog, std::move(menu));
    else Serial.println("All Lights: local presets unavailable");
}

bool takeMenu(uint32_t &revision, dial::Presets &menu) {
    if (!changed) return false;
    std::lock_guard<std::mutex> lock(catalogLock);
    revision = active ? active->revision() : 0;
    menu.swap(pendingMenu);
    changed = false;
    return true;
}

std::shared_ptr<const Catalog> current() {
    std::lock_guard<std::mutex> lock(catalogLock);
    return active;
}

bool load(std::string &stored) {
    if (!mount(false)) return false;
    struct stat meta{};
    if (state == State::Blank || ::stat("/littlefs/all-lights.json", &meta) != 0) {
        if (state != State::Blank && errno != ENOENT) return false;
        stored = empty;
        return true;
    }
    File file = LittleFS.open(path, FILE_READ);
    if (!file || !file.size() || file.size() > maxBytes) return false;
    stored.resize(file.size());
    return file.read(reinterpret_cast<uint8_t *>(&stored[0]), stored.size()) == stored.size();
}

bool save(const std::string &stored) {
    if (stored.empty() || stored.size() > maxBytes || !mount(true)) return false;
    std::shared_ptr<Catalog> next;
    dial::Presets menu;
    if (config::multiple) {
        next = std::make_shared<Catalog>();
        if (!next->decode(stored, menu)) return false;
    }
    File file = LittleFS.open(stage, FILE_WRITE);
    if (!file || file.write(reinterpret_cast<const uint8_t *>(stored.data()), stored.size()) != stored.size())
        return false;
    file.close();
    file = LittleFS.open(stage, FILE_READ);
    if (!file || file.size() != stored.size()) return false;
    uint8_t block[512];
    for (size_t offset = 0; offset < stored.size(); offset += sizeof(block)) {
        const size_t n = std::min(sizeof(block), stored.size() - offset);
        if (file.read(block, n) != n || memcmp(block, stored.data() + offset, n)) return false;
    }
    file.close();
    if (!LittleFS.rename(stage, path)) return false;
    if (next) publish(next, std::move(menu));
    return true;
}

bool clear() {
    if (!mount(false)) return false;
    if (state != State::Blank && ((LittleFS.exists(stage) && !LittleFS.remove(stage)) ||
                                  (LittleFS.exists(path) && !LittleFS.remove(path)))) return false;
    if (config::multiple) publish(nullptr, {});
    return true;
}
}
