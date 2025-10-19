// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "Configuration.h"
#include <Hoymiles.h>
#include <TaskSchedulerDeclarations.h>
#include <HTTPClient.h>
#include <memory>

class HttpPushHandlerClass {
public:
    HttpPushHandlerClass();
    void init(Scheduler& scheduler);

private:
    void loop();
    void pushData();
    String buildJsonPayload();
    bool sendHttpRequest(const String& payload);

    Task _loopTask;

    uint32_t _lastPushAttempt = 0;
    uint8_t _currentRetryCount = 0;
    uint32_t _backoffDelay = 0;

    std::unique_ptr<HTTPClient> _httpClient;

    // Configuration cache
    bool _lastEnabled = false;
    String _lastUrl;
    uint32_t _lastPublishInterval = 0;
};

extern HttpPushHandlerClass HttpPushHandler;
