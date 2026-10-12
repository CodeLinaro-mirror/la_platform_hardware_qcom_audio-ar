# Business Application definition
BA_NAME := mobile


# Audio product definitions
include vendor/qcom/opensource/audio-hal/primary-hal/configs/art/audio-modules.mk
PRODUCT_PACKAGES += $(AUDIO_MODULES)
#AUDIO_FEATURE_FLAGS
ifeq ($(TARGET_USES_QMAA_OVERRIDE_AUDIO), false)
ifeq ($(TARGET_USES_QMAA),true)
AUDIO_USE_STUB_HAL := true
endif
endif

ifneq ($(AUDIO_USE_STUB_HAL), true)
TARGET_USES_AOSP_FOR_AUDIO := false

ifneq ($(TARGET_USES_AOSP_FOR_AUDIO), true)
AUDIO_FEATURE_ENABLED_AUDIOSPHERE := true
AUDIO_FEATURE_ENABLED_3D_AUDIO := true
AUDIO_FEATURE_ENABLED_SPATIAL_AUDIO := true
endif

AUDIO_FEATURE_ENABLED_DLKM := true
AUDIO_FEATURE_ENABLED_INSTANCE_ID := true
AUDIO_FEATURE_ENABLED_DYNAMIC_LOG := true
MM_AUDIO_ENABLED_FTM := true
TARGET_USES_QCOM_MM_AUDIO := true
AUDIO_FEATURE_ENABLED_SVA_MULTI_STAGE := true
BUILD_AUDIO_TECHPACK_SOURCE := true
AUDIO_FEATURE_ENABLED_MCS := true
TARGET_AUDIO_DYNAMIC_PD_ENABLED := true
AUDIO_FEATURE_ENABLED_HFP_SERVER_CLIENT := true

ifneq ($(strip $(TARGET_USES_RRO)), true)
#Audio Specific device overlays
DEVICE_PACKAGE_OVERLAYS += vendor/qcom/opensource/audio-hal/primary-hal/configs/common/overlay
endif
PRODUCT_PACKAGES += fai__2.7.2_0.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_5.3.0_enpuv6.pmd
PRODUCT_PACKAGES += fai__2.9.0_1.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_5.3.0_enpuv6.pmd
PRODUCT_PACKAGES += fai__2.9.2_1.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_5.3.0_enpuv6.pmd
PRODUCT_PACKAGES += fai__4.8.4_0.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_5.3.0_enpuv6.pmd
PRODUCT_PACKAGES += fai__8.0.2_0.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_5.3.0_enpuv6.pmd
PRODUCT_PACKAGES += fai__3.0.0_0.0__eai_5.3.0_enpuv6.pmd
PRODUCT_PACKAGES += fai__2.7.2_0.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_5.6.0_enpuv6.pmd
PRODUCT_PACKAGES += fai__2.9.0_1.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_5.6.0_enpuv6.pmd
PRODUCT_PACKAGES += fai__2.9.2_1.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_5.6.0_enpuv6.pmd
PRODUCT_PACKAGES += fai__4.8.21_0.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_5.6.0_enpuv6.pmd
PRODUCT_PACKAGES += fai__8.0.3_0.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_5.6.0_enpuv6.pmd
PRODUCT_PACKAGES += fai__8.0.2_0.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_5.6.0_enpuv6.pmd
PRODUCT_PACKAGES += fai__3.0.0_0.0__eai_5.6.0_enpuv6.pmd
PRODUCT_PACKAGES += fai__2.7.2_0.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.2.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__2.9.0_1.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.2.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__2.9.2_1.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.2.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__4.8.4_0.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.2.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__4.8.21_0.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.2.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__8.0.2_0.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.2.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__8.0.3_0.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.2.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__3.0.0_0.0__eai_7.2.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__2.9.0_1.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.4.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__2.9.2_1.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.4.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__2.7.2_0.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.4.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__4.8.4_0.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.4.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__4.8.21_0.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.4.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__8.0.2_0.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.4.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__8.0.3_0.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.4.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__3.0.0_0.0__eai_7.4.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__2.9.0_1.2__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.4.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__2.9.2_1.2__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.4.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__2.7.2_0.2__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.4.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__4.8.4_0.2__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.4.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__4.8.21_0.2__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.4.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__4.8.14_0.2__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.4.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__8.0.2_0.2__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.4.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__8.0.3_0.2__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.4.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__15.20.1_1.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.4.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__15.20.2_1.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.4.0_enpuv7.pmd
PRODUCT_PACKAGES += fai__20.21.4_1.0__3.0.0_0.0__3.1.2_0.0__3.2.0_0.1__eai_7.4.0_enpuv7.pmd
PRODUCT_PACKAGES += ffecns_base_model.pmd
PRODUCT_PACKAGES += ffecns_uv_model.pmd
PRODUCT_PACKAGES += ffv__7.1.1_0.2__eai_7.11_enpu_v7.pmd
PRODUCT_PACKAGES += ffv__21.1.2_0.0__eai_7.11_enpu_v7.pmd

# Adding WNR Model File
PRODUCT_PACKAGES += wind_filter__1.0__48k__2ch__16b__eai_5.5.eai
PRODUCT_PACKAGES += wind_filter__1.0__48k__2ch__16b__eai_5.8.eai
PRODUCT_PACKAGES += wind_filter__1.0__48k__2ch__16b__eai_7.4.eai

# Audio configuration xml's related to Hawi
QCV_FAMILY_SKUS := art
DEVICE_SKU := art
UV_WRAPPER2 := false

CONFIG_PAL_SRC_DIR := vendor/qcom/opensource/pal/configs/qcom/$(BA_NAME)/art
CONFIG_HAL_SRC_DIR := vendor/qcom/opensource/audio-hal/primary-hal/configs/art
CONFIG_SKU_OUT_DIR := $(TARGET_COPY_OUT_VENDOR)/etc/audio/sku_$(DEVICE_SKU)

PRODUCT_COPY_FILES += \
    $(CONFIG_HAL_SRC_DIR)/audio_effects.conf:$(CONFIG_SKU_OUT_DIR)/audio_effects.conf \
    $(CONFIG_HAL_SRC_DIR)/audio_effects.xml:$(CONFIG_SKU_OUT_DIR)/audio_effects.xml \
    $(CONFIG_HAL_SRC_DIR)/audio_effects_config.xml:$(CONFIG_SKU_OUT_DIR)/audio_effects_config.xml \
    $(CONFIG_HAL_SRC_DIR)/microphone_characteristics.xml:$(TARGET_COPY_OUT_VENDOR)/etc/microphone_characteristics.xml \
    $(CONFIG_PAL_SRC_DIR)/card-defs.xml:$(TARGET_COPY_OUT_VENDOR)/etc/card-defs.xml \
    $(CONFIG_PAL_SRC_DIR)/card-defs-native.xml:$(TARGET_COPY_OUT_VENDOR)/etc/card-defs-native.xml \
    $(CONFIG_PAL_SRC_DIR)/mixer_paths_art_mtp.xml:$(CONFIG_SKU_OUT_DIR)/mixer_paths_art_mtp.xml \
    $(CONFIG_PAL_SRC_DIR)/mixer_paths_art_mtp_qmp.xml:$(CONFIG_SKU_OUT_DIR)/mixer_paths_art_mtp_qmp.xml \
    $(CONFIG_PAL_SRC_DIR)/mixer_paths_art_cdp.xml:$(CONFIG_SKU_OUT_DIR)/mixer_paths_art_cdp.xml \
    $(CONFIG_PAL_SRC_DIR)/mixer_paths_art_qrd.xml:$(CONFIG_SKU_OUT_DIR)/mixer_paths_art_qrd.xml \
    $(CONFIG_PAL_SRC_DIR)/mixer_paths_art_qrd_qmp.xml:$(CONFIG_SKU_OUT_DIR)/mixer_paths_art_qrd_qmp.xml \
    $(CONFIG_PAL_SRC_DIR)/resourcemanager_art_cdp.xml:$(CONFIG_SKU_OUT_DIR)/resourcemanager_art_cdp.xml \
    $(CONFIG_PAL_SRC_DIR)/resourcemanager_art_mtp.xml:$(CONFIG_SKU_OUT_DIR)/resourcemanager_art_mtp.xml \
    $(CONFIG_PAL_SRC_DIR)/resourcemanager_art_mtp_qmp.xml:$(CONFIG_SKU_OUT_DIR)/resourcemanager_art_mtp_qmp.xml \
    $(CONFIG_PAL_SRC_DIR)/resourcemanager_art_qrd.xml:$(CONFIG_SKU_OUT_DIR)/resourcemanager_art_qrd.xml \
    $(CONFIG_PAL_SRC_DIR)/resourcemanager_art_qrd_qmp.xml:$(CONFIG_SKU_OUT_DIR)/resourcemanager_art_qrd_qmp.xml \
    $(CONFIG_PAL_SRC_DIR)/mcs_defs_art_cdp.xml:$(CONFIG_SKU_OUT_DIR)/mcs_defs_art_cdp.xml \
    $(CONFIG_PAL_SRC_DIR)/mcs_defs_art_mtp.xml:$(CONFIG_SKU_OUT_DIR)/mcs_defs_art_mtp.xml \
    $(CONFIG_PAL_SRC_DIR)/mcs_defs_art_mtp_qmp.xml:$(CONFIG_SKU_OUT_DIR)/mcs_defs_art_mtp_qmp.xml \
    $(CONFIG_PAL_SRC_DIR)/mcs_defs_art_qrd.xml:$(CONFIG_SKU_OUT_DIR)/mcs_defs_art_qrd.xml \
    $(CONFIG_PAL_SRC_DIR)/mcs_defs_art_qrd_qmp.xml:$(CONFIG_SKU_OUT_DIR)/mcs_defs_art_qrd_qmp.xml \
    $(CONFIG_PAL_SRC_DIR)/usecaseKvManager.xml:$(TARGET_COPY_OUT_VENDOR)/etc/usecaseKvManager.xml \
    $(CONFIG_PAL_SRC_DIR)/Hapticsconfig.xml:$(TARGET_COPY_OUT_VENDOR)/etc/Hapticsconfig.xml \
    $(CONFIG_PAL_SRC_DIR)/plugin_manager.xml:$(CONFIG_SKU_OUT_DIR)/plugin_manager.xml \
    vendor/qcom/opensource/audio-hal/primary-hal/configs/common/media_codecs_vendor_audio.xml:$(TARGET_COPY_OUT_VENDOR)/etc/media_codecs_vendor_audio.xml \
    frameworks/native/data/etc/android.hardware.audio.pro.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.audio.pro.xml \
    frameworks/native/data/etc/android.hardware.audio.low_latency.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.audio.low_latency.xml \
    frameworks/native/data/etc/android.hardware.sensor.dynamic.head_tracker.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/sku_$(DEVICE_SKU)/android.hardware.sensor.dynamic.head_tracker.xml
# Copy AudioEffects config
PRODUCT_COPY_FILES += \
    hardware/interfaces/audio/aidl/default/audio_effects_config.xml:$(CONFIG_SKU_OUT_DIR)/audio_effects_config_stub.xml

# Copy Quasar config
PRODUCT_COPY_FILES += \
    $(CONFIG_HAL_SRC_DIR)/quasar_config.xml:$(CONFIG_SKU_OUT_DIR)/quasar_config.xml

#XML Audio configuration files
ifneq ($(TARGET_USES_AOSP_FOR_AUDIO), true)
PRODUCT_COPY_FILES += \
    $(CONFIG_HAL_SRC_DIR)/audio_policy_configuration.xml:$(CONFIG_SKU_OUT_DIR)/audio_policy_configuration.xml

#Audio configuration xml's common to art family
PRODUCT_COPY_FILES += \
$(foreach DEVICE_SKU, $(QCV_FAMILY_SKUS), \
    $(CONFIG_HAL_SRC_DIR)/audio_policy_configuration.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio/sku_$(DEVICE_SKU)_qssi/audio_policy_configuration.xml)

PRODUCT_COPY_FILES += \
    $(CONFIG_HAL_SRC_DIR)/audio_module_config_primary.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio/audio_module_config_primary.xml
endif

# XML config file for memory logger
PRODUCT_COPY_FILES += $(TOPDIR)vendor/qcom/opensource/audio-hal/primary-hal/configs/$(DEVICE_SKU)/mem_logger_config.xml:$(TARGET_COPY_OUT_VENDOR)/etc/mem_logger_config.xml

PRODUCT_COPY_FILES += \
    $(TOPDIR)vendor/qcom/opensource/audio-hal/primary-hal/configs/common/audio_policy_configuration.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio_policy_configuration.xml \
    $(TOPDIR)frameworks/av/services/audiopolicy/config/a2dp_audio_policy_configuration.xml:$(TARGET_COPY_OUT_VENDOR)/etc/a2dp_audio_policy_configuration.xml \
    $(TOPDIR)frameworks/av/services/audiopolicy/config/audio_policy_volumes.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio_policy_volumes.xml \
    $(TOPDIR)frameworks/av/services/audiopolicy/config/default_volume_tables.xml:$(TARGET_COPY_OUT_VENDOR)/etc/default_volume_tables.xml \
    $(TOPDIR)frameworks/av/services/audiopolicy/config/r_submix_audio_policy_configuration.xml:$(TARGET_COPY_OUT_VENDOR)/etc/r_submix_audio_policy_configuration.xml \
    $(TOPDIR)frameworks/av/services/audiopolicy/config/usb_audio_policy_configuration.xml:$(TARGET_COPY_OUT_VENDOR)/etc/usb_audio_policy_configuration.xml \
    $(TOPDIR)frameworks/av/services/audiopolicy/config/stub_audio_policy_configuration.xml:$(TARGET_COPY_OUT_VENDOR)/etc/stub_audio_policy_configuration.xml \
    $(TOPDIR)vendor/qcom/opensource/audio-hal/primary-hal/configs/common/bluetooth_qti_audio_policy_configuration.xml:$(TARGET_COPY_OUT_VENDOR)/etc/bluetooth_qti_audio_policy_configuration.xml \
    $(TOPDIR)vendor/qcom/opensource/audio-hal/primary-hal/configs/common/bluetooth_qti_hearing_aid_audio_policy_configuration.xml:$(TARGET_COPY_OUT_VENDOR)/etc/bluetooth_qti_hearing_aid_audio_policy_configuration.xml

PRODUCT_COPY_FILES += \
    $(CONFIG_HAL_SRC_DIR)/vendor_audio_interfaces.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio/vendor_audio_interfaces.xml

# Audio configuration xml's related to Maili
QCV_FAMILY_SKUS := pebble
DEVICE_SKU := pebble
UV_WRAPPER2 := false

CONFIG_PAL_SRC_DIR := vendor/qcom/opensource/pal/configs/qcom/$(BA_NAME)/art
CONFIG_HAL_SRC_DIR := vendor/qcom/opensource/audio-hal/primary-hal/configs/art
CONFIG_SKU_OUT_DIR := $(TARGET_COPY_OUT_VENDOR)/etc/audio/sku_$(DEVICE_SKU)

PRODUCT_COPY_FILES += \
    $(CONFIG_HAL_SRC_DIR)/audio_effects.conf:$(CONFIG_SKU_OUT_DIR)/audio_effects.conf \
    $(CONFIG_HAL_SRC_DIR)/audio_effects.xml:$(CONFIG_SKU_OUT_DIR)/audio_effects.xml \
    $(CONFIG_HAL_SRC_DIR)/audio_effects_config.xml:$(CONFIG_SKU_OUT_DIR)/audio_effects_config.xml \
    $(CONFIG_HAL_SRC_DIR)/microphone_characteristics.xml:$(TARGET_COPY_OUT_VENDOR)/etc/microphone_characteristics.xml \
    $(CONFIG_PAL_SRC_DIR)/card-defs.xml:$(TARGET_COPY_OUT_VENDOR)/etc/card-defs.xml \
    $(CONFIG_PAL_SRC_DIR)/card-defs-native.xml:$(TARGET_COPY_OUT_VENDOR)/etc/card-defs-native.xml \
    $(CONFIG_PAL_SRC_DIR)/mixer_paths_pebble_mtp_wcd9378.xml:$(CONFIG_SKU_OUT_DIR)/mixer_paths_pebble_mtp_wcd9378.xml \
    $(CONFIG_PAL_SRC_DIR)/mixer_paths_pebble_mtp_qmp.xml:$(CONFIG_SKU_OUT_DIR)/mixer_paths_pebble_mtp_qmp.xml \
    $(CONFIG_PAL_SRC_DIR)/mixer_paths_pebble_cdp.xml:$(CONFIG_SKU_OUT_DIR)/mixer_paths_pebble_cdp.xml \
    $(CONFIG_PAL_SRC_DIR)/mixer_paths_pebble_qrd.xml:$(CONFIG_SKU_OUT_DIR)/mixer_paths_pebble_qrd.xml \
    $(CONFIG_PAL_SRC_DIR)/mixer_paths_pebble_mtp.xml:$(CONFIG_SKU_OUT_DIR)/mixer_paths_pebble_mtp.xml \
    $(CONFIG_PAL_SRC_DIR)/resourcemanager_pebble_cdp.xml:$(CONFIG_SKU_OUT_DIR)/resourcemanager_pebble_cdp.xml \
    $(CONFIG_PAL_SRC_DIR)/resourcemanager_pebble_mtp_wcd9378.xml:$(CONFIG_SKU_OUT_DIR)/resourcemanager_pebble_mtp_wcd9378.xml \
    $(CONFIG_PAL_SRC_DIR)/resourcemanager_pebble_mtp_qmp.xml:$(CONFIG_SKU_OUT_DIR)/resourcemanager_pebble_mtp_qmp.xml \
    $(CONFIG_PAL_SRC_DIR)/resourcemanager_pebble_qrd.xml:$(CONFIG_SKU_OUT_DIR)/resourcemanager_pebble_qrd.xml \
    $(CONFIG_PAL_SRC_DIR)/resourcemanager_pebble_mtp.xml:$(CONFIG_SKU_OUT_DIR)/resourcemanager_pebble_mtp.xml \
    $(CONFIG_PAL_SRC_DIR)/usecaseKvManager.xml:$(TARGET_COPY_OUT_VENDOR)/etc/usecaseKvManager.xml \
    $(CONFIG_PAL_SRC_DIR)/Hapticsconfig.xml:$(TARGET_COPY_OUT_VENDOR)/etc/Hapticsconfig.xml \
    $(CONFIG_PAL_SRC_DIR)/plugin_manager.xml:$(CONFIG_SKU_OUT_DIR)/plugin_manager.xml \
    vendor/qcom/opensource/audio-hal/primary-hal/configs/common/media_codecs_vendor_audio.xml:$(TARGET_COPY_OUT_VENDOR)/etc/media_codecs_vendor_audio.xml \
    frameworks/native/data/etc/android.hardware.audio.pro.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.audio.pro.xml \
    frameworks/native/data/etc/android.hardware.audio.low_latency.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.audio.low_latency.xml \
    frameworks/native/data/etc/android.hardware.sensor.dynamic.head_tracker.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/sku_$(DEVICE_SKU)/android.hardware.sensor.dynamic.head_tracker.xml
# Copy AudioEffects config
PRODUCT_COPY_FILES += \
    hardware/interfaces/audio/aidl/default/audio_effects_config.xml:$(CONFIG_SKU_OUT_DIR)/audio_effects_config_stub.xml

# Copy Quasar config
PRODUCT_COPY_FILES += \
    $(CONFIG_HAL_SRC_DIR)/quasar_config.xml:$(CONFIG_SKU_OUT_DIR)/quasar_config.xml

#XML Audio configuration files
ifneq ($(TARGET_USES_AOSP_FOR_AUDIO), true)
PRODUCT_COPY_FILES += \
    $(CONFIG_HAL_SRC_DIR)/audio_policy_configuration.xml:$(CONFIG_SKU_OUT_DIR)/audio_policy_configuration.xml

#Audio configuration xml's common to art family
PRODUCT_COPY_FILES += \
$(foreach DEVICE_SKU, $(QCV_FAMILY_SKUS), \
    $(CONFIG_HAL_SRC_DIR)/audio_policy_configuration.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio/sku_$(DEVICE_SKU)_qssi/audio_policy_configuration.xml)

PRODUCT_COPY_FILES += \
    $(CONFIG_HAL_SRC_DIR)/audio_module_config_primary.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio/audio_module_config_primary.xml
endif

# XML config file for memory logger
PRODUCT_COPY_FILES += $(TOPDIR)vendor/qcom/opensource/audio-hal/primary-hal/configs/$(DEVICE_SKU)/mem_logger_config.xml:$(TARGET_COPY_OUT_VENDOR)/etc/mem_logger_config.xml

# Audio configuration xml's related to Mavros
QCV_FAMILY_SKUS := coast
DEVICE_SKU := coast
UV_WRAPPER2 := false

CONFIG_PAL_SRC_DIR := vendor/qcom/opensource/pal/configs/qcom/$(BA_NAME)/art
CONFIG_HAL_SRC_DIR := vendor/qcom/opensource/audio-hal/primary-hal/configs/art
CONFIG_SKU_OUT_DIR := $(TARGET_COPY_OUT_VENDOR)/etc/audio/sku_$(DEVICE_SKU)

PRODUCT_COPY_FILES += \
    $(CONFIG_HAL_SRC_DIR)/audio_effects.conf:$(CONFIG_SKU_OUT_DIR)/audio_effects.conf \
    $(CONFIG_HAL_SRC_DIR)/audio_effects.xml:$(CONFIG_SKU_OUT_DIR)/audio_effects.xml \
    $(CONFIG_HAL_SRC_DIR)/audio_effects_config.xml:$(CONFIG_SKU_OUT_DIR)/audio_effects_config.xml \
    $(CONFIG_HAL_SRC_DIR)/microphone_characteristics.xml:$(TARGET_COPY_OUT_VENDOR)/etc/microphone_characteristics.xml \
    $(CONFIG_PAL_SRC_DIR)/card-defs.xml:$(TARGET_COPY_OUT_VENDOR)/etc/card-defs.xml \
    $(CONFIG_PAL_SRC_DIR)/card-defs-native.xml:$(TARGET_COPY_OUT_VENDOR)/etc/card-defs-native.xml \
    $(CONFIG_PAL_SRC_DIR)/mixer_paths_coast_mtp_wcd9378.xml:$(CONFIG_SKU_OUT_DIR)/mixer_paths_coast_mtp_wcd9378.xml \
    $(CONFIG_PAL_SRC_DIR)/mixer_paths_coast_mtp_qmp.xml:$(CONFIG_SKU_OUT_DIR)/mixer_paths_coast_mtp_qmp.xml \
    $(CONFIG_PAL_SRC_DIR)/mixer_paths_coast_qrd.xml:$(CONFIG_SKU_OUT_DIR)/mixer_paths_coast_qrd.xml \
    $(CONFIG_PAL_SRC_DIR)/mixer_paths_coast_mtp.xml:$(CONFIG_SKU_OUT_DIR)/mixer_paths_coast_mtp.xml \
    $(CONFIG_PAL_SRC_DIR)/resourcemanager_coast_mtp_wcd9378.xml:$(CONFIG_SKU_OUT_DIR)/resourcemanager_coast_mtp_wcd9378.xml \
    $(CONFIG_PAL_SRC_DIR)/resourcemanager_coast_mtp_qmp.xml:$(CONFIG_SKU_OUT_DIR)/resourcemanager_coast_mtp_qmp.xml \
    $(CONFIG_PAL_SRC_DIR)/resourcemanager_coast_qrd.xml:$(CONFIG_SKU_OUT_DIR)/resourcemanager_coast_qrd.xml \
    $(CONFIG_PAL_SRC_DIR)/resourcemanager_coast_mtp.xml:$(CONFIG_SKU_OUT_DIR)/resourcemanager_coast_mtp.xml \
    $(CONFIG_PAL_SRC_DIR)/usecaseKvManager.xml:$(TARGET_COPY_OUT_VENDOR)/etc/usecaseKvManager.xml \
    $(CONFIG_PAL_SRC_DIR)/Hapticsconfig.xml:$(TARGET_COPY_OUT_VENDOR)/etc/Hapticsconfig.xml \
    $(CONFIG_PAL_SRC_DIR)/plugin_manager.xml:$(CONFIG_SKU_OUT_DIR)/plugin_manager.xml \
    vendor/qcom/opensource/audio-hal/primary-hal/configs/common/media_codecs_vendor_audio.xml:$(TARGET_COPY_OUT_VENDOR)/etc/media_codecs_vendor_audio.xml \
    frameworks/native/data/etc/android.hardware.audio.pro.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.audio.pro.xml \
    frameworks/native/data/etc/android.hardware.audio.low_latency.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.audio.low_latency.xml \
    frameworks/native/data/etc/android.hardware.sensor.dynamic.head_tracker.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/sku_$(DEVICE_SKU)/android.hardware.sensor.dynamic.head_tracker.xml
# Copy AudioEffects config
PRODUCT_COPY_FILES += \
    hardware/interfaces/audio/aidl/default/audio_effects_config.xml:$(CONFIG_SKU_OUT_DIR)/audio_effects_config_stub.xml

# Copy Quasar config
PRODUCT_COPY_FILES += \
    $(CONFIG_HAL_SRC_DIR)/quasar_config.xml:$(CONFIG_SKU_OUT_DIR)/quasar_config.xml

#XML Audio configuration files
ifneq ($(TARGET_USES_AOSP_FOR_AUDIO), true)
PRODUCT_COPY_FILES += \
    $(CONFIG_HAL_SRC_DIR)/audio_policy_configuration.xml:$(CONFIG_SKU_OUT_DIR)/audio_policy_configuration.xml

#Audio configuration xml's common to art family
PRODUCT_COPY_FILES += \
$(foreach DEVICE_SKU, $(QCV_FAMILY_SKUS), \
    $(CONFIG_HAL_SRC_DIR)/audio_policy_configuration.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio/sku_$(DEVICE_SKU)_qssi/audio_policy_configuration.xml)

PRODUCT_COPY_FILES += \
    $(CONFIG_HAL_SRC_DIR)/audio_module_config_primary.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio/audio_module_config_primary.xml
endif

# XML config file for memory logger
PRODUCT_COPY_FILES += $(TOPDIR)vendor/qcom/opensource/audio-hal/primary-hal/configs/$(DEVICE_SKU)/mem_logger_config.xml:$(TARGET_COPY_OUT_VENDOR)/etc/mem_logger_config.xml

ifneq (,$(filter userdebug eng, $(TARGET_BUILD_VARIANT)))
PRODUCT_COPY_FILES += \
    $(TOPDIR)vendor/qcom/opensource/audio-hal/primary-hal/configs/common/init.qti.audio.debug.sh:$(TARGET_COPY_OUT_VENDOR)/bin/init.qti.audio.debug.sh
endif
# Reduce AF standby time for playback threads (except offload)
PRODUCT_PROPERTY_OVERRIDES += \
   ro.audio.flinger_standbytime_ms=2000

# override usecase validator to true, needed for BT gaming usecases
PRODUCT_PROPERTY_OVERRIDES += \
   ro.audio.usecase_validator_enabled=true

# timecheck timeout value for audio in ms
PRODUCT_PROPERTY_OVERRIDES += \
    vendor.audio_hal.timecheck_timeoutMS=8000

# Low latency audio buffer size in frames
PRODUCT_PROPERTY_OVERRIDES += \
    vendor.audio_hal.period_size=192

# period multiplier for low latency capture tracks
PRODUCT_PROPERTY_OVERRIDES += \
    vendor.audio.ull_record_period_multiplier=2
#Enable audio track offload by default
PRODUCT_PROPERTY_OVERRIDES += \
vendor.audio.offload.track.enable=true
#Disable Multiple offload sesison
PRODUCT_PROPERTY_OVERRIDES += \
vendor.audio.offload.multiple.enabled=false
#flac sw decoder 24 bit decode capability
PRODUCT_PROPERTY_OVERRIDES += \
vendor.audio.flac.sw.decoder.24bit=true

# A2DP offload support
PRODUCT_PROPERTY_OVERRIDES += \
ro.bluetooth.a2dp_offload.supported=true

# Disable A2DP offload
PRODUCT_PROPERTY_OVERRIDES += \
persist.bluetooth.a2dp_offload.disabled=false

# A2DP offload DSP supported encoder list
PRODUCT_PROPERTY_OVERRIDES += \
persist.bluetooth.a2dp_offload.cap=sbc-aac-aptx-aptxhd-ldac

#enable software decoders for ALAC and APE
PRODUCT_PROPERTY_OVERRIDES += \
vendor.audio.use.sw.alac.decoder=true
PRODUCT_PROPERTY_OVERRIDES += \
vendor.audio.use.sw.ape.decoder=true

#enable software decoder for MPEG-H
PRODUCT_PROPERTY_OVERRIDES += \
vendor.audio.use.sw.mpegh.decoder=true

#disable hw aac encoder by default in AR
PRODUCT_PROPERTY_OVERRIDES += \
vendor.audio.hw.aac.encoder=false
#ADM Buffering size in ms
PRODUCT_PROPERTY_OVERRIDES += \
vendor.audio.adm.buffering.ms=3

#enable headset calibration
PRODUCT_PROPERTY_OVERRIDES += \
vendor.audio.volume.headset.gain.depcal=true

#Enable ats thread enable
PRODUCT_PROPERTY_OVERRIDES += \
persist.vendor.audio.atsthread.enable=true


endif
#enable keytone FR
PRODUCT_PROPERTY_OVERRIDES += \
vendor.audio.hal.output.suspend.supported=true
#enable AAC frame ctl for A2DP sinks
PRODUCT_PROPERTY_OVERRIDES += \
persist.vendor.bt.aac_frm_ctl.enabled=true

#enable VBR frame ctl
PRODUCT_PROPERTY_OVERRIDES += \
persist.vendor.bt.aac_vbr_frm_ctl.enabled=true
#add dynamic feature flags here
PRODUCT_PROPERTY_OVERRIDES += \
vendor.audio.feature.a2dp_offload.enable=true \
vendor.audio.feature.battery_listener.enable=true \
vendor.audio.feature.hfp.enable=true \
vendor.audio.feature.kpi_optimize.enable=true \
vendor.audio.feature.dmabuf.cma.memory.enable=false

AUDIO_FEATURE_ENABLED_GKI := true
BUILD_AUDIO_TECHPACK_SOURCE := true

# eAI Version Configuration
# Hawi (art) or Maili (pebble) → eAI 7.4 | Mavros (coast) → eAI 7.11
ifneq ($(filter art pebble, $(TARGET_BOARD_PLATFORM)),)
  AUDIO_FEATURE_EAI_VERSION_MAIN  := 7
  AUDIO_FEATURE_EAI_VERSION_MINOR := 4
else ifneq ($(filter coast, $(TARGET_BOARD_PLATFORM)),)
  AUDIO_FEATURE_EAI_VERSION_MAIN  := 7
  AUDIO_FEATURE_EAI_VERSION_MINOR := 11
endif

include vendor/qcom/opensource/audio-hal/primary-hal/configs/$(TARGET_BOARD_PLATFORM)/audio-properties.mk
# C2 Audio
include vendor/qcom/opensource/audio-hal/primary-hal/configs/$(TARGET_BOARD_PLATFORM)/codec2_config.mk
