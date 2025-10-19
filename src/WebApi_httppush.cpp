// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Copyright (C) 2022-2025 Thomas Basler and others
 */
#include "WebApi_httppush.h"
#include "Configuration.h"
#include "WebApi.h"
#include "WebApi_errors.h"
#include "helper.h"
#include <AsyncJson.h>

void WebApiHttpPushClass::init(AsyncWebServer& server, Scheduler& scheduler)
{
    using std::placeholders::_1;

    server.on("/api/httppush/status", HTTP_GET, std::bind(&WebApiHttpPushClass::onHttpPushStatus, this, _1));
    server.on("/api/httppush/config", HTTP_GET, std::bind(&WebApiHttpPushClass::onHttpPushAdminGet, this, _1));
    server.on("/api/httppush/config", HTTP_POST, std::bind(&WebApiHttpPushClass::onHttpPushAdminPost, this, _1));
}

void WebApiHttpPushClass::onHttpPushStatus(AsyncWebServerRequest* request)
{
    if (!WebApi.checkCredentialsReadonly(request)) {
        return;
    }

    AsyncJsonResponse* response = new AsyncJsonResponse();
    auto& root = response->getRoot();
    const CONFIG_T& config = Configuration.get();

    root["httppush_enabled"] = config.HttpPush.Enabled;
    root["httppush_url"] = config.HttpPush.Url;
    root["httppush_auth_header"] = config.HttpPush.AuthHeaderName;
    root["httppush_publish_interval"] = config.HttpPush.PublishInterval;
    root["httppush_retry_attempts"] = config.HttpPush.RetryAttempts;
    root["httppush_request_timeout"] = config.HttpPush.RequestTimeout;

    WebApi.sendJsonResponse(request, response, __FUNCTION__, __LINE__);
}

void WebApiHttpPushClass::onHttpPushAdminGet(AsyncWebServerRequest* request)
{
    if (!WebApi.checkCredentials(request)) {
        return;
    }

    AsyncJsonResponse* response = new AsyncJsonResponse();
    auto& root = response->getRoot();
    const CONFIG_T& config = Configuration.get();

    root["httppush_enabled"] = config.HttpPush.Enabled;
    root["httppush_url"] = config.HttpPush.Url;
    root["httppush_auth_token"] = config.HttpPush.AuthToken;
    root["httppush_auth_header"] = config.HttpPush.AuthHeaderName;
    root["httppush_publish_interval"] = config.HttpPush.PublishInterval;
    root["httppush_retry_attempts"] = config.HttpPush.RetryAttempts;
    root["httppush_request_timeout"] = config.HttpPush.RequestTimeout;

    WebApi.sendJsonResponse(request, response, __FUNCTION__, __LINE__);
}

void WebApiHttpPushClass::onHttpPushAdminPost(AsyncWebServerRequest* request)
{
    if (!WebApi.checkCredentials(request)) {
        return;
    }

    AsyncJsonResponse* response = new AsyncJsonResponse();
    JsonDocument root;
    if (!WebApi.parseRequestData(request, response, root)) {
        return;
    }

    auto& retMsg = response->getRoot();

    // Validate all required fields are present
    if (!(root["httppush_enabled"].is<bool>()
            && root["httppush_url"].is<String>()
            && root["httppush_auth_token"].is<String>()
            && root["httppush_auth_header"].is<String>()
            && root["httppush_publish_interval"].is<uint32_t>()
            && root["httppush_retry_attempts"].is<uint8_t>()
            && root["httppush_request_timeout"].is<uint32_t>())) {
        retMsg["message"] = "Values are missing!";
        retMsg["code"] = WebApiError::GenericValueMissing;
        WebApi.sendJsonResponse(request, response, __FUNCTION__, __LINE__);
        return;
    }

    // Validate URL if HTTP Push is enabled
    if (root["httppush_enabled"].as<bool>()) {
        String url = root["httppush_url"].as<String>();

        if (url.length() == 0 || url.length() > HTTP_PUSH_MAX_URL_STRLEN) {
            retMsg["message"] = "HTTP Push URL must be between 1 and " STR(HTTP_PUSH_MAX_URL_STRLEN) " characters long!";
            retMsg["code"] = WebApiError::HttpPushUrlLength;
            retMsg["param"]["max"] = HTTP_PUSH_MAX_URL_STRLEN;
            WebApi.sendJsonResponse(request, response, __FUNCTION__, __LINE__);
            return;
        }

        // Basic URL validation
        if (!url.startsWith("http://") && !url.startsWith("https://")) {
            retMsg["message"] = "HTTP Push URL must start with http:// or https://";
            retMsg["code"] = WebApiError::HttpPushUrlInvalid;
            WebApi.sendJsonResponse(request, response, __FUNCTION__, __LINE__);
            return;
        }

        // Validate auth token length
        if (root["httppush_auth_token"].as<String>().length() > HTTP_PUSH_MAX_TOKEN_STRLEN) {
            retMsg["message"] = "Auth token must not be longer than " STR(HTTP_PUSH_MAX_TOKEN_STRLEN) " characters!";
            retMsg["code"] = WebApiError::HttpPushAuthTokenLength;
            retMsg["param"]["max"] = HTTP_PUSH_MAX_TOKEN_STRLEN;
            WebApi.sendJsonResponse(request, response, __FUNCTION__, __LINE__);
            return;
        }

        // Validate auth header name length
        if (root["httppush_auth_header"].as<String>().length() == 0 ||
            root["httppush_auth_header"].as<String>().length() > HTTP_PUSH_MAX_HEADER_NAME_STRLEN) {
            retMsg["message"] = "Auth header name must be between 1 and " STR(HTTP_PUSH_MAX_HEADER_NAME_STRLEN) " characters long!";
            retMsg["code"] = WebApiError::HttpPushAuthHeaderLength;
            retMsg["param"]["max"] = HTTP_PUSH_MAX_HEADER_NAME_STRLEN;
            WebApi.sendJsonResponse(request, response, __FUNCTION__, __LINE__);
            return;
        }

        // Validate publish interval (minimum 5 seconds, maximum 1 hour)
        uint32_t interval = root["httppush_publish_interval"].as<uint32_t>();
        if (interval < 5 || interval > 3600) {
            retMsg["message"] = "Publish interval must be between 5 and 3600 seconds!";
            retMsg["code"] = WebApiError::HttpPushPublishInterval;
            retMsg["param"]["min"] = 5;
            retMsg["param"]["max"] = 3600;
            WebApi.sendJsonResponse(request, response, __FUNCTION__, __LINE__);
            return;
        }

        // Validate retry attempts (maximum 10)
        uint8_t retries = root["httppush_retry_attempts"].as<uint8_t>();
        if (retries > 10) {
            retMsg["message"] = "Retry attempts must not exceed 10!";
            retMsg["code"] = WebApiError::HttpPushRetryAttempts;
            retMsg["param"]["max"] = 10;
            WebApi.sendJsonResponse(request, response, __FUNCTION__, __LINE__);
            return;
        }

        // Validate request timeout (minimum 1 second, maximum 60 seconds)
        uint32_t timeout = root["httppush_request_timeout"].as<uint32_t>();
        if (timeout < 1000 || timeout > 60000) {
            retMsg["message"] = "Request timeout must be between 1000 and 60000 milliseconds!";
            retMsg["code"] = WebApiError::HttpPushRequestTimeout;
            retMsg["param"]["min"] = 1000;
            retMsg["param"]["max"] = 60000;
            WebApi.sendJsonResponse(request, response, __FUNCTION__, __LINE__);
            return;
        }
    }

    // Write configuration
    auto configGuard = Configuration.getWriteGuard();
    CONFIG_T& config = configGuard.getConfig();

    config.HttpPush.Enabled = root["httppush_enabled"].as<bool>();
    strlcpy(config.HttpPush.Url, root["httppush_url"].as<String>().c_str(), sizeof(config.HttpPush.Url));
    strlcpy(config.HttpPush.AuthToken, root["httppush_auth_token"].as<String>().c_str(), sizeof(config.HttpPush.AuthToken));
    strlcpy(config.HttpPush.AuthHeaderName, root["httppush_auth_header"].as<String>().c_str(), sizeof(config.HttpPush.AuthHeaderName));
    config.HttpPush.PublishInterval = root["httppush_publish_interval"].as<uint32_t>();
    config.HttpPush.RetryAttempts = root["httppush_retry_attempts"].as<uint8_t>();
    config.HttpPush.RequestTimeout = root["httppush_request_timeout"].as<uint32_t>();

    // Save configuration
    if (!Configuration.write()) {
        retMsg["message"] = "Failed to save configuration!";
        retMsg["code"] = WebApiError::GenericWriteFailed;
        WebApi.sendJsonResponse(request, response, __FUNCTION__, __LINE__);
        return;
    }

    retMsg["type"] = "success";
    retMsg["message"] = "Settings saved!";
    retMsg["code"] = WebApiError::GenericSuccess;

    WebApi.sendJsonResponse(request, response, __FUNCTION__, __LINE__);
}
