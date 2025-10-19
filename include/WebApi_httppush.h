// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <TaskSchedulerDeclarations.h>
#include <ESPAsyncWebServer.h>

class WebApiHttpPushClass {
public:
    void init(AsyncWebServer& server, Scheduler& scheduler);

private:
    void onConfigGet(AsyncWebServerRequest* request);
    void onConfigPost(AsyncWebServerRequest* request, AsyncWebServerResponse* response, uint8_t* data, size_t len, size_t index, size_t total);
};

extern WebApiHttpPushClass WebApiHttpPush;