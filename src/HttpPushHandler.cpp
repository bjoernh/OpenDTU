// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Copyright (C) 2022-2025 Thomas Basler and others
 */
#include "HttpPushHandler.h"
#include "Configuration.h"
#include "Hoymiles.h"
#include "Utils.h"
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <TaskScheduler.h>
#include <esp_log.h>

#undef TAG
static const char* TAG = "HttpPush";

HttpPushHandlerClass HttpPushHandler;

HttpPushHandlerClass::HttpPushHandlerClass()
    : _loopTask(TASK_IMMEDIATE, TASK_FOREVER, std::bind(&HttpPushHandlerClass::loop, this))
    , _initialized(false)
    , _lastPushTime(0)
{
}

void HttpPushHandlerClass::init(Scheduler& scheduler)
{
    ESP_LOGD(TAG, "Initializing HTTP push handler");

    scheduler.addTask(_loopTask);
    _loopTask.enable();

    _initialized = true;
    ESP_LOGI(TAG, "HTTP push handler initialized");
}

void HttpPushHandlerClass::loop()
{
    if (!_initialized) {
        return;
    }

    const CONFIG_T& config = Configuration.get();
    
    // Check if HTTP push is enabled
    if (!config.HttpPush.Enabled) {
        _loopTask.disable();
        return;
    }

    // Only check for pushing at the configured interval
    uint32_t now = millis();
    if (now - _lastPushTime >= (config.HttpPush.PushInterval * 1000)) {
        push();
        _lastPushTime = now;
    }
}

void HttpPushHandlerClass::push()
{
    const CONFIG_T& config = Configuration.get();
    
    // Check if HTTP push is enabled
    if (!config.HttpPush.Enabled) {
        return;
    }

    // Check if we have a valid URL and token
    if (strlen(config.HttpPush.Url) == 0 || strlen(config.HttpPush.Token) == 0) {
        ESP_LOGW(TAG, "HTTP push not configured - URL or token missing");
        return;
    }

    ESP_LOGD(TAG, "Attempting to push data to HTTP API");

    // Create JSON payload
    JsonDocument doc;
    
    if (!buildJsonPayload(doc)) {
        ESP_LOGE(TAG, "Failed to build JSON payload");
        return;
    }

    // Serialize to string
    String jsonString;
    serializeJson(doc, jsonString);
    
    ESP_LOGD(TAG, "JSON payload: %s", jsonString.c_str());

    // Perform HTTP request with retry logic
    HTTPClient http;
    http.begin(config.HttpPush.Url);
    http.addHeader("Content-Type", "application/json");
    http.addHeader("Authorization", String("Bearer ") + config.HttpPush.Token);
    
    // Set timeout
    http.setTimeout(config.HttpPush.Timeout);
    
    int httpResponseCode = -1;
    uint8_t attempts = 0;
    
    do {
        ESP_LOGD(TAG, "Sending HTTP request (attempt %d/%d)", attempts + 1, config.HttpPush.RetryAttempts + 1);
        httpResponseCode = http.POST(jsonString);
    
        if (httpResponseCode > 0) {
            String response = http.getString();
            ESP_LOGI(TAG, "HTTP Response code: %d, Response: %s", httpResponseCode, response.c_str());
            break; // Success, exit retry loop
        } else {
            ESP_LOGE(TAG, "Error on HTTP request (attempt %d): %s", attempts + 1, http.errorToString(httpResponseCode).c_str());
        
            if (attempts < config.HttpPush.RetryAttempts) {
                ESP_LOGI(TAG, "Retrying in %d ms...", 1000 * (attempts + 1));
                delay(1000 * (attempts + 1)); // Exponential backoff
            }
        }
    } while (++attempts <= config.HttpPush.RetryAttempts);
    
    if (httpResponseCode <= 0) {
        ESP_LOGE(TAG, "All retry attempts failed for HTTP push");
    }
    
    http.end();
}

bool HttpPushHandlerClass::buildJsonPayload(JsonDocument& doc)
{
    const CONFIG_T& config = Configuration.get();
    
    // Add timestamp (ISO 8601 format)
    char timestamp[32];
    Utils::getTimeDateString(timestamp, sizeof(timestamp));
    doc["timestamp"] = timestamp;

    // Add inverter data
    JsonObject inverter = doc.createNestedObject("inverter");
    
    // Get all inverters from Hoymiles
    size_t numInverters = Hoymiles.getNumInverters();
    if (numInverters == 0) {
        ESP_LOGW(TAG, "No inverters found to push");
        return false;
    }

    // Process each inverter
    for (size_t i = 0; i < numInverters; i++) {
        auto inv = Hoymiles.getInverterByPos(i);
        if (inv == nullptr) {
            continue;
        }
        
        JsonObject invData = inverter.createNestedObject(String(inv->serial()));
        
        // Add basic info
        invData["serial"] = String(inv->serial());
        
        // Add runtime data if available
        if (inv->getTotalAcPower() > 0 || inv->getTotalDcPower() > 0) {
            invData["total_ac_power"] = inv->getTotalAcPower();
            invData["total_dc_power"] = inv->getTotalDcPower();
            invData["yield_total"] = inv->getYieldTotal();
            invData["yield_day"] = inv->getYieldDay();
            
            // Add channel data if available
            for (uint8_t c = 0; c < inv->getChannelCount(); c++) {
                JsonObject channel = invData.createNestedObject(String(c));
                channel["ac_power"] = inv->getChannelFieldValue(c, FLD_PAC);
                channel["dc_voltage"] = inv->getChannelFieldValue(c, FLD_UDC);
                channel["dc_current"] = inv->getChannelFieldValue(c, FLD_IDC);
                channel["yield_total"] = inv->getChannelFieldValue(c, FLD_YT);
                channel["yield_day"] = inv->getChannelFieldValue(c, FLD_YD);
            }
        }
    }

    return true;
}