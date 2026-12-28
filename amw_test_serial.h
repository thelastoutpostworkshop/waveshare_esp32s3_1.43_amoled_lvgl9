#pragma once

// Arduino Maker Workshop v1. Include only in a development build.
#include <Arduino.h>
#include <cJSON.h>
#include <esp_random.h>

static bool runLevelTest(const char *name, cJSON *metrics);

static void handleLevelRequest(const char *line)
{
    // No arrays, escapes or nested parameters are needed for these three tests.
    const char *paramsStart = strchr(line, '{');
    if (!paramsStart || strpbrk(line, "[\\"))
        return;
    paramsStart = strchr(paramsStart + 1, '{');
    if (!paramsStart || strchr(paramsStart + 1, '{'))
        return;

    cJSON *request = cJSON_ParseWithOpts(line, nullptr, true);
    if (!request)
        return;
    auto field = [request](const char *key) { return cJSON_GetObjectItemCaseSensitive(request, key); };
    const char *id = cJSON_GetStringValue(field("id"));
    const char *name = cJSON_GetStringValue(field("name"));
    const char *command = cJSON_GetStringValue(field("command"));
    const cJSON *params = field("params");
    const char *idChars = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz._-";
    if (cJSON_GetNumberValue(field("amw")) == 1 && command && !strcmp(command, "test") &&
        id && isalnum((unsigned char)*id) && strlen(id) <= 64 && strspn(id, idChars) == strlen(id) &&
        cJSON_IsObject(params) && !params->child &&
        name && (!strcmp(name, "imu") || !strcmp(name, "bubble") || !strcmp(name, "touch")))
    {
        cJSON *metrics = cJSON_CreateObject();
        if (metrics)
        {
            const bool ok = runLevelTest(name, metrics);
            char *json = cJSON_PrintUnformatted(metrics);
            if (json)
            {
                Serial.printf("{\"amw\":1,\"id\":\"%s\",\"status\":\"%s\",\"metrics\":%s}\n",
                              id, ok ? "passed" : "failed", json);
                cJSON_free(json);
            }
            cJSON_Delete(metrics);
        }
    }
    cJSON_Delete(request);
}

static void pollLevelTests()
{
    static char build[] = __DATE__ "-" __TIME__;
    static const unsigned long boot = esp_random();
    static uint32_t lastAnnouncement;
    const uint32_t now = millis();
    if (now - lastAnnouncement >= 1000)
    {
        lastAnnouncement = now;
        for (char &c : build)
            if (c == ' ' || c == ':') c = '-';
        Serial.printf("{\"amw\":1,\"type\":\"ready\",\"firmware\":\"surface-level\","
                      "\"build\":\"%s\",\"boot\":\"%08lx\",\"tests\":[\"imu\",\"bubble\",\"touch\"]}\n", build, boot);
    }

    static char line[256];
    static size_t used;
    static bool discard;
    for (int budget = 128; budget > 0 && Serial.available(); --budget)
    {
        const int c = Serial.read();
        if (c < 0) break;
        if (c == '\n')
        {
            line[used] = '\0';
            if (used && !discard) handleLevelRequest(line);
            used = 0;
            discard = false;
            break;
        }
        if (c == 0 || used == sizeof(line) - 1) discard = true;
        if (!discard) line[used++] = char(c);
    }
}
