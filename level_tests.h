#pragma once

// Development only. Runs on the LVGL thread and never changes the UI or IMU.
#include "amw_test_serial.h"

static struct
{
    uint32_t updates, updatedAt;
    int x, y;
    float angleX, angleY;
    bool centered;
} lastBubble;

static void recordBubbleUpdate(int x, int y, float angleX, float angleY, bool centered)
{
    lastBubble = {lastBubble.updates + 1, millis(), x, y, angleX, angleY, centered};
}

static bool labelMatches(const char *text, float degrees)
{
    char *end;
    const float value = strtof(text, &end);
    return end != text && !strcmp(end, "°") && fabsf(value - degrees) <= 0.051f;
}

static bool runLevelTest(const char *name, cJSON *metrics)
{
    if (!strcmp(name, "imu"))
    {
        uint8_t id = 0;
        qmi8658_read_reg(Qmi8658Register_WhoAmI, &id, 1);
        cJSON_AddNumberToObject(metrics, "who_am_i", id);
        ImuData sample;
        if (!imuSamples || xQueuePeek(imuSamples, &sample, 0) != pdTRUE)
            return false;
        const uint32_t age = millis() - sample.sampledAt;
        const float *a = sample.acc;
        const float magnitude = sqrtf(a[0]*a[0] + a[1]*a[1] + a[2]*a[2]);
        cJSON_AddNumberToObject(metrics, "sample_ms", sample.sampledAt);
        cJSON_AddNumberToObject(metrics, "age_ms", age);
        if (!isfinite(magnitude)) return false;
        cJSON_AddNumberToObject(metrics, "ax_m_s2", a[0]);
        cJSON_AddNumberToObject(metrics, "ay_m_s2", a[1]);
        cJSON_AddNumberToObject(metrics, "az_m_s2", a[2]);
        cJSON_AddNumberToObject(metrics, "norm_m_s2", magnitude);
        return id == 5 && age < SAMPLE_TIMEOUT_MS && magnitude > 7 && magnitude < 13;
    }

    if (!strcmp(name, "bubble"))
    {
        if (!uic_bubble || !uic_Label_x || !uic_Label_y || !uic_target_on || !uic_target_off)
            return false;
        const int x = lv_obj_get_style_x(uic_bubble, LV_PART_MAIN);
        const int y = lv_obj_get_style_y(uic_bubble, LV_PART_MAIN);
        const char *labelX = lv_label_get_text(uic_Label_x);
        const char *labelY = lv_label_get_text(uic_Label_y);
        const uint32_t age = millis() - lastBubble.updatedAt;
        const bool centered = !lv_obj_has_flag(uic_target_on, LV_OBJ_FLAG_HIDDEN);
        cJSON_AddNumberToObject(metrics, "updates", lastBubble.updates);
        cJSON_AddNumberToObject(metrics, "age_ms", age);
        cJSON_AddNumberToObject(metrics, "x_px", x);
        cJSON_AddNumberToObject(metrics, "y_px", y);
        cJSON_AddStringToObject(metrics, "label_x", labelX);
        cJSON_AddStringToObject(metrics, "label_y", labelY);
        cJSON_AddBoolToObject(metrics, "centered", centered);
        cJSON_AddBoolToObject(metrics, "level_screen", lv_screen_active() == ui_Screen1);
        return lastBubble.updates && age < SAMPLE_TIMEOUT_MS &&
               !lv_obj_has_flag(uic_bubble, LV_OBJ_FLAG_HIDDEN) &&
               centered == lastBubble.centered && centered == lv_obj_has_flag(uic_target_off, LV_OBJ_FLAG_HIDDEN) &&
               x == lastBubble.x && y == lastBubble.y && x >= 0 && y >= 0 &&
               x + lv_obj_get_width(uic_bubble) <= DISPLAY_WIDTH &&
               y + lv_obj_get_height(uic_bubble) <= DISPLAY_HEIGHT &&
               labelMatches(labelX, lastBubble.angleX) && labelMatches(labelY, lastBubble.angleY);
    }

    if (!strcmp(name, "touch"))
    {
        uint8_t raw[5] = {};
        const bool readOk = I2C_read_buff(I2C_ADDR_FT3168, 0x02, raw, sizeof(raw)) == ESP_OK;
        lv_indev_t *device = lv_indev_get_next(nullptr);
        if (!device) return false;
        lv_point_t p;
        lv_indev_get_point(device, &p);
        const bool pressed = lv_indev_get_state(device) == LV_INDEV_STATE_PRESSED;
        cJSON_AddBoolToObject(metrics, "i2c_ok", readOk);
        cJSON_AddNumberToObject(metrics, "touch_status", raw[0]);
        cJSON_AddNumberToObject(metrics, "raw_x", ((raw[1] & 15) << 8) | raw[2]);
        cJSON_AddNumberToObject(metrics, "raw_y", ((raw[3] & 15) << 8) | raw[4]);
        uint8_t chip = 0, vendor = 0;
        if (I2C_read_buff(I2C_ADDR_FT3168, 0xA3, &chip, 1) == ESP_OK)
            cJSON_AddNumberToObject(metrics, "chip_id", chip);
        if (I2C_read_buff(I2C_ADDR_FT3168, 0xA8, &vendor, 1) == ESP_OK)
            cJSON_AddNumberToObject(metrics, "vendor_id", vendor);
        cJSON_AddBoolToObject(metrics, "pressed", pressed);
        cJSON_AddNumberToObject(metrics, "lvgl_x", p.x);
        cJSON_AddNumberToObject(metrics, "lvgl_y", p.y);
        return readOk && raw[0] <= 2 && (!pressed ||
               (p.x >= 0 && p.x < DISPLAY_WIDTH && p.y >= 0 && p.y < DISPLAY_HEIGHT));
    }
    return false;
}
