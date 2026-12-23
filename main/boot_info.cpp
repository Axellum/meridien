#include "boot_info.h"

#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"

#include "ecran/nvs_ouverture.hpp"

namespace ecran {

namespace {

const char *TAG = "boot_info";
const char *kNamespace = "ecran";
const char *kKeyBootCount = "boots";

const char *reset_reason_fr(esp_reset_reason_t reason) {
    switch (reason) {
    case ESP_RST_POWERON:
        return "mise sous tension";
    case ESP_RST_SW:
        return "redémarrage logiciel";
    case ESP_RST_PANIC:
        return "plantage (exception)";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:
        return "chien de garde";
    case ESP_RST_BROWNOUT:
        return "chute de tension";
    case ESP_RST_DEEPSLEEP:
        return "sortie de veille profonde";
    case ESP_RST_USB:
        return "réinitialisation par l'USB";
    case ESP_RST_EXT:
        return "broche de réinitialisation";
    default:
        return "cause inconnue";
    }
}

// La vraie puce, pour nvs_ouverture::ouvrir (qui décide ; ici on ne fait que traduire et exécuter).
struct PuceNvs {
    esp_err_t derniere = ESP_OK;

    nvs_ouverture::Etat init() {
        derniere = nvs_flash_init();
        if (derniere == ESP_OK) {
            return nvs_ouverture::Etat::Ouverte;
        }
        ESP_LOGW(TAG, "nvs_flash_init : %s", esp_err_to_name(derniere));
        if (derniere == ESP_ERR_NVS_NO_FREE_PAGES) {
            return nvs_ouverture::Etat::PagesPleines;
        }
        return derniere == ESP_ERR_NVS_NEW_VERSION_FOUND ? nvs_ouverture::Etat::AutreFormat
                                                         : nvs_ouverture::Etat::ErreurAutre;
    }
    bool effacer() {
        const esp_err_t err = nvs_flash_erase();
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "nvs_flash_erase : %s", esp_err_to_name(err));
        }
        return err == ESP_OK;
    }
    void attendre(std::uint32_t ms) { vTaskDelay(pdMS_TO_TICKS(ms)); }
};

} // namespace

BootInfo boot_info_load() {
    BootInfo info = {0, false, false, false, reset_reason_fr(esp_reset_reason())};
    ESP_LOGI(TAG, "cause du redémarrage : %s (code %d)", info.reset_reason, static_cast<int>(esp_reset_reason()));

    PuceNvs puce;
    const nvs_ouverture::Resultat nvs = nvs_ouverture::ouvrir(puce);
    info.reglages_lisibles = nvs.lisible;
    info.reglages_effaces = nvs.reformatee;
    if (nvs.reformatee) {
        ESP_LOGW(TAG, "mémoire des réglages reformatée : les réglages repartent de zéro");
    }
    if (!nvs.lisible) {
        ESP_LOGE(TAG, "mémoire des réglages illisible après %d essais (%s) : démarrage sans réglages%s", nvs.essais,
                 esp_err_to_name(puce.derniere), nvs.reformatee ? "" : ", rien n'est effacé");
        return info;
    }

    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open(kNamespace, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_open : %s", esp_err_to_name(err));
        return info;
    }
    uint32_t count = 0;
    err = nvs_get_u32(handle, kKeyBootCount, &count);
    if (err != ESP_OK && err != ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGW(TAG, "lecture du compteur : %s", esp_err_to_name(err));
    }
    count += 1;
    err = nvs_set_u32(handle, kKeyBootCount, count);
    if (err == ESP_OK) {
        err = nvs_commit(handle);
    }
    nvs_close(handle);
    info.boot_count = count;
    info.counter_persistent = (err == ESP_OK);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "écriture du compteur : %s", esp_err_to_name(err));
    }
    ESP_LOGI(TAG, "démarrage n° %u", static_cast<unsigned>(count));
    return info;
}

} // namespace ecran
