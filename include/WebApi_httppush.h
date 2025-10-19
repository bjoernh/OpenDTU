// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <ESPAsyncWebServer.h>
#include <TaskSchedulerDeclarations.h>

class WebApiHttpPushClass {
public:
    void init(AsyncWebServer& server, Scheduler& scheduler);

private:
    void onHttpPushStatus(AsyncWebServerRequest* request);
    void onHttpPushAdminGet(AsyncWebServerRequest* request);
    void onHttpPushAdminPost(AsyncWebServerRequest* request);
};
