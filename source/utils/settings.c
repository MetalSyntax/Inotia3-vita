/*
 * Copyright (C) 2021      Andy Nguyen
 * Copyright (C) 2022-2023 Volodymyr Atamanenko
 *
 * This software may be modified and distributed under the terms
 * of the MIT license. See the LICENSE file for details.
 */

#include <stdio.h>
#include <string.h>
#include "settings.h"

#define CONFIG_FILE_PATH DATA_PATH"config.txt"

int  setting_sampleSetting;
bool setting_sampleSetting2;
unsigned int setting_button_remap[SETTING_BUTTON_REMAP_COUNT];
int setting_fps;
int setting_filter;
int setting_aspect;
int setting_msaa;
int setting_show_fps;
int setting_hud_hidden;
int setting_lang;

void settings_reset() {
    setting_sampleSetting  = 1;
    setting_sampleSetting2 = true;
    setting_fps = 15;
    setting_filter = 0;
    setting_aspect = 0;
    setting_msaa = 0;
    setting_show_fps = 0;
    setting_hud_hidden = 1;
    setting_lang = 0;
    for (int i = 0; i < SETTING_BUTTON_REMAP_COUNT; i++) setting_button_remap[i] = 0;
}

void settings_load() {
    settings_reset();

    char buffer[30];
    int value;

    FILE *config = fopen(CONFIG_FILE_PATH, "r");

    if (config) {
        while (EOF != fscanf(config, "%[^ ] %d\n", buffer, &value)) {
            if 		(strcmp("setting_sampleSetting", buffer) == 0) 	setting_sampleSetting  = (int)value;
            else if (strcmp("setting_sampleSetting2", buffer) == 0) setting_sampleSetting2 = (bool)value;
            else if (strcmp("setting_fps", buffer) == 0) setting_fps = value;
            else if (strcmp("setting_filter", buffer) == 0) setting_filter = value != 0;
            else if (strcmp("setting_aspect", buffer) == 0) setting_aspect = value != 0;
            else if (strcmp("setting_msaa", buffer) == 0) setting_msaa = (value >= 0 && value <= 2) ? value : 0;
            else if (strcmp("setting_show_fps", buffer) == 0) setting_show_fps = value != 0;
            else if (strcmp("setting_hud_hidden", buffer) == 0) setting_hud_hidden = value != 0;
            else if (strcmp("setting_lang", buffer) == 0) setting_lang = (value >= 0 && value <= 2) ? value : 0;
            else {
                for (int i = 0; i < SETTING_BUTTON_REMAP_COUNT; i++) {
                    char key[30];
                    snprintf(key, sizeof(key), "button_remap_%d", i);
                    if (strcmp(key, buffer) == 0) {
                        setting_button_remap[i] = (unsigned int) value;
                        break;
                    }
                }
            }
        }
        fclose(config);
    }
    if (setting_fps < 15 || setting_fps > 30) setting_fps = 15; // config.txt is user-editable
}

void settings_save() {
    FILE *config = fopen(CONFIG_FILE_PATH, "w+");

    if (config) {
        fprintf(config, "%s %d\n", "setting_sampleSetting", (int)(setting_sampleSetting));
        fprintf(config, "%s %d\n", "setting_sampleSetting2", (int)(setting_sampleSetting2));
        fprintf(config, "%s %d\n", "setting_fps", setting_fps);
        fprintf(config, "%s %d\n", "setting_filter", setting_filter);
        fprintf(config, "%s %d\n", "setting_aspect", setting_aspect);
        fprintf(config, "%s %d\n", "setting_msaa", setting_msaa);
        fprintf(config, "%s %d\n", "setting_show_fps", setting_show_fps);
        fprintf(config, "%s %d\n", "setting_hud_hidden", setting_hud_hidden);
        fprintf(config, "%s %d\n", "setting_lang", setting_lang);
        for (int i = 0; i < SETTING_BUTTON_REMAP_COUNT; i++) {
            fprintf(config, "button_remap_%d %u\n", i, setting_button_remap[i]);
        }
        fclose(config);
    }
}
