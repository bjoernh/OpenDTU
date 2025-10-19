// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "Configuration.h"
#include <TaskSchedulerDeclarations.h>
#include <cstdint>

class HttpPushHandlerClass {
public:
    HttpPushHandlerClass();
    void init(Scheduler& scheduler);
    void loop();
    void push();

private:
    Task _loopTask;
    bool _initialized;
    uint32_t _lastPushTime;
    bool buildJsonPayload(JsonDocument& doc);
};

extern HttpPushHandlerClass HttpPushHandler;