// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Copyright (C) 2022-2025 Thomas Basler and others
 */
#include "WebApi_httppush.h"
#include "WebApi.h"
#include "ArduinoJson.h"
#include "Configuration.h"
#include <AsyncJson.h>
#include <ESPAsyncWebServer.h>

void WebApiHttpPushClass::init(AsyncWebServer& server, Scheduler& scheduler)
{
    using std::bind;
    using namespace std::placeholders;

    server.on("/api/httppush/config", HTTP_GET, 
        bind(&WebApiHttpPushClass::onConfigGet, this, _1));
    server.on("/api/httppush/config", HTTP_POST, 
        bind(&WebApiHttpPushClass::onConfigPost, this, _1, _2, _3, _4, _5));
}

void WebApiHttpPushClass::onConfigGet(AsyncWebServerRequest* request)
{
    if (!WebApi.checkCredentials(request)) {
        return;
    }

    AsyncJsonResponse* response = new AsyncJsonResponse();
    JsonObject root = response->getRoot();
    
    const CONFIG_T& config = Configuration.get();
    
    root["enabled"] = config.HttpPush.Enabled;
    root["url"] = config.HttpPush.Url;
    root["token"] = config.HttpPush.Token;
    root["push_interval"] = config.HttpPush.PushInterval;
    root["retry_attempts"] = config.HttpPush.RetryAttempts;
    root["timeout"] = config.HttpPush.Timeout;

    response->setLength();
    request->send(response);
}

void WebApiHttpPushClass::onConfigPost(AsyncWebServerRequest* request, AsyncWebServerResponse* response, uint8_t* data, size_t len, size_t index, size_t total)
{
    if (!WebApi.checkCredentials(request)) {
        return;
    }

    if (index == 0) {
        // First chunk - parse the JSON
        AsyncJsonResponse* response = new AsyncJsonResponse();
        JsonObject root = response->getRoot();
        
        DeserializationError error = deserializeJson(*response->getJsonDocument(), data, len);
        if (error) {
            root["message"] = "Failed to parse JSON";
            root["error"] = error.c_str();
            response->setLength();
            request->send(response);
            return;
        }

        // Validate URL
        const char* url = response->getJsonDocument()->as<JsonObject>()["url"];
        if (url && strlen(url) > 0) {
            // Basic validation - check if it starts with http:// or https://
            if (strncmp(url, "http://", 7) != 0 && strncmp(url, "https://", 8) != 0) {
                root["message"] = "Invalid URL format";
                response->setLength();
                request->send(response);
                return;
            }
        }

        // Validate interval
        const uint32_t pushInterval = response->getJsonDocument()->as<JsonObject>()["push_interval"];
        if (pushInterval < 10) {
            root["message"] = "Push interval must be at least 10 seconds";
            response->setLength();
            request->send(response);
            return;
        }

        // Validate retry attempts
        const uint8_t retryAttempts = response->getJsonDocument()->as<JsonObject>()["retry_attempts"];
        if (retryAttempts > 10) {
            root["message"] = "Retry attempts must be less than or equal to 10";
            response->setLength();
            request->send(response);
            return;
        }

        // Validate timeout
        const uint32_t timeout = response->getJsonDocument()->as<JsonObject>()["timeout"];
        if (timeout < 1000 || timeout > 30000) {
            root["message"] = "Timeout must be between 1000 and 30000 milliseconds";
            response->setLength();
            request->send(response);
            return;
        }

        // If validation passes, update configuration
        ConfigurationClass::WriteGuard wg = Configuration.getWriteGuard();
        CONFIG_T& config = wg.getConfig();
        
        config.HttpPush.Enabled = response->getJsonDocument()->as<JsonObject>()["enabled"] | false;
        strlcpy(config.HttpPush.Url, response->getJsonDocument()->as<JsonObject>()["url"] | "", sizeof(config.HttpPush.Url));
        strlcpy(config.HttpPush.Token, response->getJsonDocument()->as<JsonObject>()["token"] | "", sizeof(config.HttpPush.Token));
        config.HttpPush.PushInterval = response->getJsonDocument()->as<JsonObject>()["push_interval"] | HTTP_PUSH_INTERVAL;
        config.HttpPush.RetryAttempts = response->getJsonDocument()->as<JsonObject>()["retry_attempts"] | HTTP_PUSH_RETRY_ATTEMPTS;
        config.HttpPush.Timeout = response->getJsonDocument()->as<JsonObject>()["timeout"] | HTTP_PUSH_TIMEOUT;

        if (!Configuration.write()) {
            root["message"] = "Failed to save configuration";
            response->setLength();
            request->send(response);
            return;
        }

        root["message"] = "Configuration saved successfully";

        response->setLength();
        request->send(response);
    }
}

WebApiHttpPushClass WebApiHttpPush;