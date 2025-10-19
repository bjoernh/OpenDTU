// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Copyright (C) 2022-2025 Thomas Basler and others
 */
#include "HttpPushHandler.h"
#include "NetworkSettings.h"
#include "Utils.h"
#include <ArduinoJson.h>
#include <esp_log.h>
#include <ctime>

#undef TAG
static const char* TAG = "httppush";

HttpPushHandlerClass HttpPushHandler;

HttpPushHandlerClass::HttpPushHandlerClass()
    : _loopTask(TASK_IMMEDIATE, TASK_FOREVER, std::bind(&HttpPushHandlerClass::loop, this))
{
}

void HttpPushHandlerClass::init(Scheduler& scheduler)
{
    const CONFIG_T& config = Configuration.get();

    _lastEnabled = config.HttpPush.Enabled;
    _lastUrl = String(config.HttpPush.Url);
    _lastPublishInterval = config.HttpPush.PublishInterval;

    scheduler.addTask(_loopTask);
    _loopTask.setInterval(config.HttpPush.PublishInterval * TASK_SECOND);

    if (config.HttpPush.Enabled) {
        _loopTask.enable();
        ESP_LOGI(TAG, "HTTP Push Handler initialized. URL: %s, Interval: %d seconds",
                 config.HttpPush.Url, config.HttpPush.PublishInterval);
    } else {
        ESP_LOGI(TAG, "HTTP Push Handler disabled");
    }
}

void HttpPushHandlerClass::loop()
{
    const CONFIG_T& config = Configuration.get();

    ESP_LOGD(TAG, "HTTP Push loop called. Enabled: %d, URL: %s", config.HttpPush.Enabled, config.HttpPush.Url);

    // Update interval if it changed
    if (_lastPublishInterval != config.HttpPush.PublishInterval) {
        _lastPublishInterval = config.HttpPush.PublishInterval;
        _loopTask.setInterval(config.HttpPush.PublishInterval * TASK_SECOND);
        ESP_LOGI(TAG, "Publish interval changed to %d seconds", config.HttpPush.PublishInterval);
    }

    // Check if enabled status changed
    if (_lastEnabled != config.HttpPush.Enabled) {
        _lastEnabled = config.HttpPush.Enabled;
        if (config.HttpPush.Enabled) {
            ESP_LOGI(TAG, "HTTP Push enabled dynamically");
            _loopTask.enable();
            ESP_LOGI(TAG, "Loop task enabled, will push every %d seconds", config.HttpPush.PublishInterval);
        } else {
            ESP_LOGI(TAG, "HTTP Push disabled dynamically");
            _loopTask.disable();
            return;
        }
    }

    // Check if URL changed
    if (_lastUrl != String(config.HttpPush.Url)) {
        _lastUrl = String(config.HttpPush.Url);
        ESP_LOGI(TAG, "HTTP Push URL updated: %s", config.HttpPush.Url);
    }

    // Skip if disabled
    if (!config.HttpPush.Enabled) {
        ESP_LOGD(TAG, "HTTP Push is disabled, skipping");
        return;
    }

    // Skip if URL is empty
    if (strlen(config.HttpPush.Url) == 0) {
        ESP_LOGW(TAG, "HTTP Push URL is empty, skipping push");
        return;
    }

    // Check if network is connected
    if (!NetworkSettings.isConnected()) {
        ESP_LOGW(TAG, "Network not connected, skipping push");
        _loopTask.forceNextIteration();
        return;
    }

    // Check if radios are idle
    if (!Hoymiles.isAllRadioIdle()) {
        ESP_LOGD(TAG, "Radios busy, postponing push");
        _loopTask.forceNextIteration();
        return;
    }

    // Check if we need to apply backoff delay
    if (_backoffDelay > 0 && (millis() - _lastPushAttempt) < _backoffDelay) {
        ESP_LOGD(TAG, "In backoff period, waiting %lu ms...", _backoffDelay - (millis() - _lastPushAttempt));
        return;
    }

    ESP_LOGI(TAG, "All checks passed, performing push...");

    // Perform the push
    pushData();
}

void HttpPushHandlerClass::pushData()
{
    const CONFIG_T& config = Configuration.get();

    _lastPushAttempt = millis();

    ESP_LOGI(TAG, "=== Starting HTTP Push ===");
    ESP_LOGI(TAG, "Target URL: %s", config.HttpPush.Url);
    ESP_LOGI(TAG, "Retry attempts: %d/%d", _currentRetryCount, config.HttpPush.RetryAttempts);

    // Build JSON payload
    String payload = buildJsonPayload();

    if (payload.length() == 0) {
        ESP_LOGW(TAG, "Empty payload (no inverter data available), skipping push");
        return;
    }

    ESP_LOGI(TAG, "Payload built: %d bytes", payload.length());
    ESP_LOGD(TAG, "Payload preview: %s", payload.substring(0, min(200, (int)payload.length())).c_str());

    // Send HTTP request (will be fully implemented in Subtask 4)
    bool success = sendHttpRequest(payload);

    if (success) {
        ESP_LOGI(TAG, "Successfully pushed data to API");
        _currentRetryCount = 0;
        _backoffDelay = 0;
    } else {
        ESP_LOGE(TAG, "Failed to push data to API (attempt %d/%d)",
                 _currentRetryCount + 1, config.HttpPush.RetryAttempts);

        _currentRetryCount++;

        if (_currentRetryCount >= config.HttpPush.RetryAttempts) {
            ESP_LOGE(TAG, "Max retry attempts reached, resetting counter");
            _currentRetryCount = 0;
            _backoffDelay = 0;
        } else {
            // Exponential backoff: 5s, 10s, 20s, etc.
            _backoffDelay = 5000 * (1 << _currentRetryCount);
            ESP_LOGI(TAG, "Will retry in %d seconds", _backoffDelay / 1000);
        }
    }
}

String HttpPushHandlerClass::buildJsonPayload()
{
    ESP_LOGD(TAG, "Building JSON payload...");

    JsonDocument doc;

    // Get current timestamp in ISO 8601 format
    struct tm timeinfo;
    char timeStringBuff[50];
    if (!getLocalTime(&timeinfo, 5)) {
        ESP_LOGW(TAG, "Failed to obtain time for payload");
        // Use empty timestamp if time not available
        strlcpy(timeStringBuff, "", sizeof(timeStringBuff));
    } else {
        // Format as ISO 8601: YYYY-MM-DDTHH:MM:SS+00:00
        strftime(timeStringBuff, sizeof(timeStringBuff), "%Y-%m-%dT%H:%M:%S%z", &timeinfo);

        // strftime %z produces +0100 format, but ISO 8601 requires +01:00
        // Insert colon in timezone offset if present
        size_t len = strlen(timeStringBuff);
        if (len >= 3 && (timeStringBuff[len-3] == '+' || timeStringBuff[len-3] == '-')) {
            // No timezone offset formatting needed for some platforms
        } else if (len >= 5) {
            // Insert colon: change +0100 to +01:00
            char temp[3];
            temp[0] = timeStringBuff[len-2];
            temp[1] = timeStringBuff[len-1];
            temp[2] = '\0';
            timeStringBuff[len-2] = ':';
            timeStringBuff[len-1] = temp[0];
            timeStringBuff[len] = temp[1];
            timeStringBuff[len+1] = '\0';
        }
    }

    doc["timestamp"] = String(timeStringBuff);
    doc["dtu_serial"] = String(Configuration.get().Dtu.Serial, HEX);

    // Create array for inverter measurements
    JsonArray inverters = doc["inverters"].to<JsonArray>();

    // Loop through all inverters
    uint8_t inverterCount = 0;
    for (uint8_t i = 0; i < Hoymiles.getNumInverters(); i++) {
        auto inv = Hoymiles.getInverterBySerial(Hoymiles.getInverterByPos(i)->serial());
        if (inv == nullptr) {
            continue;
        }

        // Skip if inverter has no recent data
        if (inv->Statistics()->getLastUpdate() == 0) {
            ESP_LOGD(TAG, "Inverter %s has no data, skipping", inv->serialString().c_str());
            continue;
        }

        JsonObject invObj = inverters.add<JsonObject>();
        invObj["serial"] = inv->serialString();
        invObj["name"] = inv->name();
        invObj["reachable"] = inv->isReachable();
        invObj["producing"] = inv->isProducing();

        // Last update timestamp (seconds since epoch)
        if (inv->Statistics()->getLastUpdate() > 0) {
            invObj["last_update"] = std::time(0) - (millis() - inv->Statistics()->getLastUpdate()) / 1000;
        } else {
            invObj["last_update"] = 0;
        }

        // Add measurements object
        JsonObject measurements = invObj["measurements"].to<JsonObject>();

        // Add AC channel data (inverter output)
        for (auto& c : inv->Statistics()->getChannelsByType(TYPE_AC)) {
            if (inv->Statistics()->hasChannelFieldValue(TYPE_AC, c, FLD_PAC)) {
                measurements["power_ac"] = inv->Statistics()->getChannelFieldValue(TYPE_AC, c, FLD_PAC);
            }
            if (inv->Statistics()->hasChannelFieldValue(TYPE_AC, c, FLD_UAC)) {
                measurements["voltage_ac"] = inv->Statistics()->getChannelFieldValue(TYPE_AC, c, FLD_UAC);
            }
            if (inv->Statistics()->hasChannelFieldValue(TYPE_AC, c, FLD_IAC)) {
                measurements["current_ac"] = inv->Statistics()->getChannelFieldValue(TYPE_AC, c, FLD_IAC);
            }
            if (inv->Statistics()->hasChannelFieldValue(TYPE_AC, c, FLD_F)) {
                measurements["frequency"] = inv->Statistics()->getChannelFieldValue(TYPE_AC, c, FLD_F);
            }
            if (inv->Statistics()->hasChannelFieldValue(TYPE_AC, c, FLD_PF)) {
                measurements["power_factor"] = inv->Statistics()->getChannelFieldValue(TYPE_AC, c, FLD_PF);
            }
            if (inv->Statistics()->hasChannelFieldValue(TYPE_AC, c, FLD_T)) {
                measurements["temperature"] = inv->Statistics()->getChannelFieldValue(TYPE_AC, c, FLD_T);
            }
            if (inv->Statistics()->hasChannelFieldValue(TYPE_AC, c, FLD_EFF)) {
                measurements["efficiency"] = inv->Statistics()->getChannelFieldValue(TYPE_AC, c, FLD_EFF);
            }
            if (inv->Statistics()->hasChannelFieldValue(TYPE_AC, c, FLD_YD)) {
                measurements["yield_day"] = inv->Statistics()->getChannelFieldValue(TYPE_AC, c, FLD_YD);
            }
            if (inv->Statistics()->hasChannelFieldValue(TYPE_AC, c, FLD_YT)) {
                measurements["yield_total"] = inv->Statistics()->getChannelFieldValue(TYPE_AC, c, FLD_YT);
            }
        }

        // Add total DC power from inverter stats
        if (inv->Statistics()->hasChannelFieldValue(TYPE_INV, CH0, FLD_PDC)) {
            measurements["power_dc"] = inv->Statistics()->getChannelFieldValue(TYPE_INV, CH0, FLD_PDC);
        }

        // Add DC channel data (panel strings)
        JsonArray dcChannels = invObj["dc_channels"].to<JsonArray>();
        for (auto& c : inv->Statistics()->getChannelsByType(TYPE_DC)) {
            JsonObject dcChan = dcChannels.add<JsonObject>();
            dcChan["channel"] = static_cast<uint8_t>(c) + 1;

            // Get channel name from config
            INVERTER_CONFIG_T* inv_cfg = Configuration.getInverterConfig(inv->serial());
            if (inv_cfg != nullptr && strlen(inv_cfg->channel[c].Name) > 0) {
                dcChan["name"] = inv_cfg->channel[c].Name;
            }

            if (inv->Statistics()->hasChannelFieldValue(TYPE_DC, c, FLD_PDC)) {
                dcChan["power"] = inv->Statistics()->getChannelFieldValue(TYPE_DC, c, FLD_PDC);
            }
            if (inv->Statistics()->hasChannelFieldValue(TYPE_DC, c, FLD_UDC)) {
                dcChan["voltage"] = inv->Statistics()->getChannelFieldValue(TYPE_DC, c, FLD_UDC);
            }
            if (inv->Statistics()->hasChannelFieldValue(TYPE_DC, c, FLD_IDC)) {
                dcChan["current"] = inv->Statistics()->getChannelFieldValue(TYPE_DC, c, FLD_IDC);
            }
            if (inv->Statistics()->hasChannelFieldValue(TYPE_DC, c, FLD_YD)) {
                dcChan["yield_day"] = inv->Statistics()->getChannelFieldValue(TYPE_DC, c, FLD_YD);
            }
            if (inv->Statistics()->hasChannelFieldValue(TYPE_DC, c, FLD_YT)) {
                dcChan["yield_total"] = inv->Statistics()->getChannelFieldValue(TYPE_DC, c, FLD_YT);
            }
            if (inv->Statistics()->hasChannelFieldValue(TYPE_DC, c, FLD_IRR)) {
                dcChan["irradiation"] = inv->Statistics()->getChannelFieldValue(TYPE_DC, c, FLD_IRR);
            }
        }

        inverterCount++;
    }

    if (inverterCount == 0) {
        ESP_LOGW(TAG, "No inverters with data available");
        return "";
    }

    if (!Utils::checkJsonAlloc(doc, __FUNCTION__, __LINE__)) {
        return "";
    }

    String output;
    serializeJson(doc, output);

    ESP_LOGD(TAG, "Built payload with %d inverters, size: %d bytes", inverterCount, output.length());

    return output;
}

bool HttpPushHandlerClass::sendHttpRequest(const String& payload)
{
    const CONFIG_T& config = Configuration.get();

    ESP_LOGI(TAG, "--- Sending HTTP POST ---");
    ESP_LOGI(TAG, "URL: %s", config.HttpPush.Url);
    ESP_LOGI(TAG, "Timeout: %d ms", config.HttpPush.RequestTimeout);
    ESP_LOGI(TAG, "Payload size: %d bytes", payload.length());

    // Create HTTP client if not exists
    if (!_httpClient) {
        _httpClient = std::make_unique<HTTPClient>();
        ESP_LOGD(TAG, "HTTP client created");
    }

    // Configure HTTP client
    bool beginResult = _httpClient->begin(config.HttpPush.Url);
    if (!beginResult) {
        ESP_LOGE(TAG, "Failed to begin HTTP client (invalid URL?)");
        return false;
    }
    ESP_LOGD(TAG, "HTTP client initialized");

    _httpClient->setTimeout(config.HttpPush.RequestTimeout);

    // Set headers
    _httpClient->addHeader("Content-Type", "application/json");

    // Add authentication header if token is provided
    if (strlen(config.HttpPush.AuthToken) > 0) {
        String headerName = String(config.HttpPush.AuthHeaderName);
        String headerValue;

        // Check if header name starts with "Bearer" or similar auth schemes
        if (headerName.equalsIgnoreCase("Authorization")) {
            // If the token doesn't already start with a scheme, prepend "Bearer "
            String token = String(config.HttpPush.AuthToken);
            if (!token.startsWith("Bearer ") && !token.startsWith("Basic ") &&
                !token.startsWith("Token ") && !token.startsWith("ApiKey ")) {
                headerValue = "Bearer " + token;
            } else {
                headerValue = token;
            }
        } else {
            // For custom headers, use token as-is
            headerValue = String(config.HttpPush.AuthToken);
        }

        _httpClient->addHeader(headerName, headerValue);
        ESP_LOGD(TAG, "Added auth header: %s", headerName.c_str());
    }

    // Add user agent
    _httpClient->addHeader("User-Agent", "OpenDTU-HttpPush/1.0");

    // Send POST request
    ESP_LOGD(TAG, "Sending payload (%d bytes)", payload.length());
    int httpResponseCode = _httpClient->POST(payload);

    // Process response
    bool success = false;

    if (httpResponseCode > 0) {
        ESP_LOGI(TAG, "HTTP Response code: %d", httpResponseCode);

        // Get response body
        String response = _httpClient->getString();

        if (httpResponseCode >= 200 && httpResponseCode < 300) {
            ESP_LOGI(TAG, "Request successful");
            success = true;

            // Log response if debug enabled
            if (response.length() > 0 && response.length() < 500) {
                ESP_LOGD(TAG, "Response: %s", response.c_str());
            } else if (response.length() > 0) {
                ESP_LOGD(TAG, "Response length: %d bytes (too long to log)", response.length());
            }
        } else if (httpResponseCode >= 400 && httpResponseCode < 500) {
            ESP_LOGE(TAG, "Client error %d: %s", httpResponseCode,
                     response.length() > 0 ? response.c_str() : "No response body");
        } else if (httpResponseCode >= 500) {
            ESP_LOGE(TAG, "Server error %d: %s", httpResponseCode,
                     response.length() > 0 ? response.c_str() : "No response body");
        } else {
            ESP_LOGW(TAG, "Unexpected HTTP code %d: %s", httpResponseCode,
                     response.length() > 0 ? response.c_str() : "No response body");
        }
    } else {
        // HTTP client error
        const char* errorStr = "Unknown error";
        switch (httpResponseCode) {
            case HTTPC_ERROR_CONNECTION_REFUSED:
                errorStr = "Connection refused";
                break;
            case HTTPC_ERROR_SEND_HEADER_FAILED:
                errorStr = "Send header failed";
                break;
            case HTTPC_ERROR_SEND_PAYLOAD_FAILED:
                errorStr = "Send payload failed";
                break;
            case HTTPC_ERROR_NOT_CONNECTED:
                errorStr = "Not connected";
                break;
            case HTTPC_ERROR_CONNECTION_LOST:
                errorStr = "Connection lost";
                break;
            case HTTPC_ERROR_NO_STREAM:
                errorStr = "No stream";
                break;
            case HTTPC_ERROR_NO_HTTP_SERVER:
                errorStr = "No HTTP server";
                break;
            case HTTPC_ERROR_TOO_LESS_RAM:
                errorStr = "Too little RAM";
                break;
            case HTTPC_ERROR_ENCODING:
                errorStr = "Encoding error";
                break;
            case HTTPC_ERROR_STREAM_WRITE:
                errorStr = "Stream write error";
                break;
            case HTTPC_ERROR_READ_TIMEOUT:
                errorStr = "Read timeout";
                break;
        }

        ESP_LOGE(TAG, "HTTP request failed: %s (code: %d)", errorStr, httpResponseCode);
    }

    // Clean up
    _httpClient->end();

    return success;
}
