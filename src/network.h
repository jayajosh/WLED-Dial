#pragma once

#include "room.h"
#include "wled.h"

namespace network {
struct Status {
    wled::DeviceName name;
    uint32_t address = 0;
    uint32_t requests=0, failures=0, latency=0;
    dial::Link link = dial::Link::Connecting;
    bool duplicate = false;
};
bool begin();
void service(dial::Room &room, uint32_t now);
Status status(int id);
bool probe(const std::string &host, Status &result);
}
