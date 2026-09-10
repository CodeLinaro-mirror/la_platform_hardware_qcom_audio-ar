/*
 * Copyright (c) 2023-2025 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#define LOG_TAG "AHAL_Utils_QTI"

#include <regex>

#include <android-base/logging.h>
#include <audio_utils/format.h>
#include <qti-audio-core/Utils.h>

using ::aidl::android::media::audio::common::AudioDevice;
using ::aidl::android::media::audio::common::AudioDeviceDescription;
using ::aidl::android::media::audio::common::AudioDeviceType;
using ::aidl::android::media::audio::common::AudioDeviceAddress;
using ::aidl::android::media::audio::common::AudioFormatDescription;
using ::aidl::android::media::audio::common::AudioPortConfig;
using ::aidl::android::media::audio::common::AudioPortExt;
using ::aidl::android::media::audio::common::AudioProfile;
using ::aidl::android::media::audio::common::AudioIoFlags;
using ::aidl::android::media::audio::common::AudioInputFlags;
using ::aidl::android::media::audio::common::AudioOutputFlags;
using ::aidl::android::media::audio::common::AudioPortExt;
using ::aidl::android::media::audio::common::AudioSource;
using ::aidl::android::media::audio::common::AudioPortMixExtUseCase;

using ::aidl::android::media::audio::common::AudioChannelLayout;
using aidl::android::hardware::audio::common::SourceMetadata;
using aidl::android::hardware::audio::common::SinkMetadata;
using aidl::android::hardware::audio::common::PlaybackTrackMetadata;
using aidl::android::hardware::audio::common::RecordTrackMetadata;


using ::aidl::android::hardware::audio::core::VendorParameter;
using ::aidl::android::media::audio::common::Int;

using ::aidl::qti::audio::core::VString;

namespace qti::audio::core {

BufferFormatConverter::BufferFormatConverter(audio_format_t inFormat, audio_format_t outFormat,
                                             size_t bufSize) {
    mInFormat = inFormat;
    mOutFormat = outFormat;
    mAllocSize = bufSize;
    mInBytesPerSample = audio_bytes_per_sample(inFormat);
    mOutBytesPerSample = audio_bytes_per_sample(outFormat);
    int sizeoffloat = sizeof(float);
    mBuffer = std::make_unique<uint8_t[]>(mAllocSize);
    if (!mBuffer) {
        LOG(ERROR) << __func__ << " failed to init convert buffer";
        // alloc size to 0, so convert won't operate
        mAllocSize = 0;
    }
    LOG(VERBOSE) << __func__ << "inFormat " << inFormat << " outFormat " << mOutFormat
                 << " inBytesPerSample " << mInBytesPerSample << " outBytesPerSample "
                 << mOutBytesPerSample << " size " << mAllocSize;
}

std::optional<std::pair<uint8_t*, size_t>> BufferFormatConverter::convert(const void* buffer,
                                                                          size_t bytes) {
    if (bytes > mAllocSize) {
        LOG(ERROR) << " Error writing" << bytes << " to convertBuffer of capacity " << mAllocSize;
        return std::nullopt;
    }
    size_t frames = bytes / mInBytesPerSample;
    memcpy_by_audio_format(mBuffer.get(), mOutFormat, buffer, mInFormat, frames);
    uint8_t* outBuffer = reinterpret_cast<uint8_t*>(mBuffer.get());
    return std::make_pair(outBuffer, frames * mOutBytesPerSample);
}

bool isMixPortConfig(const AudioPortConfig& audioPortConfig) noexcept {
    return audioPortConfig.ext.getTag() == AudioPortExt::Tag::mix;
};

bool isInputMixPortConfig(const AudioPortConfig& audioPortConfig) noexcept {
    return isMixPortConfig(audioPortConfig) && audioPortConfig.flags &&
           audioPortConfig.flags.value().getTag() == AudioIoFlags::Tag::input;
}

bool isDevicePortConfig(const AudioPortConfig& audioPortConfig) noexcept {
    return audioPortConfig.ext.getTag() == AudioPortExt::Tag::device;
};

const AudioProfile* getSupportedAudioProfile(const std::vector<AudioProfile>& profiles,
                                             const AudioFormatDescription& format,
                                             const std::optional<AudioChannelLayout>& channelMask,
                                             const std::optional<Int>& sampleRate) noexcept {
    auto isSupportedProfile = [&](const auto& profile) {
        if (profile.format != format) {
            return false;
        }
        if (channelMask.has_value() &&
            std::find(profile.channelMasks.begin(), profile.channelMasks.end(),
                      channelMask.value()) == profile.channelMasks.end()) {
            return false;
        }
        if (sampleRate.has_value() &&
            std::find(profile.sampleRates.begin(), profile.sampleRates.end(),
                      sampleRate.value().value) == profile.sampleRates.end()) {
            return false;
        }
        return true;
    };
    if (auto profilesIt = std::find_if(profiles.begin(), profiles.end(), isSupportedProfile);
        profilesIt != profiles.end()) {
        return &(*profilesIt);
    }
    return nullptr;
}

AudioChannelLayout pickNearestChannelMask(const std::vector<AudioChannelLayout>& candidates,
                                          const AudioChannelLayout& requested) noexcept {
    const size_t requestedCount = getChannelCount(requested);
    const AudioChannelLayout* nearest = nullptr;
    size_t nearestCount = 0;
    size_t nearestDistance = 0;
    for (const auto& candidate : candidates) {
        const size_t candidateCount = getChannelCount(candidate);
        const size_t distance = candidateCount > requestedCount
                ? candidateCount - requestedCount
                : requestedCount - candidateCount;
        if (nearest == nullptr || distance < nearestDistance ||
            (distance == nearestDistance && candidateCount > nearestCount)) {
            nearest = &candidate;
            nearestCount = candidateCount;
            nearestDistance = distance;
        }
    }
    return *nearest;
}

int32_t pickNearestSampleRate(const std::vector<int32_t>& candidates,
                              int32_t requested) noexcept {
    int32_t nearest = candidates.front();
    int64_t nearestDistance = std::abs(static_cast<int64_t>(nearest) - requested);
    for (int32_t candidate : candidates) {
        const int64_t distance = std::abs(static_cast<int64_t>(candidate) - requested);
        if (distance < nearestDistance || (distance == nearestDistance && candidate > nearest)) {
            nearest = candidate;
            nearestDistance = distance;
        }
    }
    return nearest;
}

const AudioProfile* findNearestSupportedProfile(
        const std::vector<AudioProfile>& profiles, const AudioFormatDescription& requestedFormat,
        const std::optional<AudioChannelLayout>& requestedChannelMask,
        const std::optional<Int>& requestedSampleRate,
        std::optional<AudioChannelLayout>* decidedChannelMask,
        std::optional<Int>* decidedSampleRate) noexcept {
    decidedChannelMask->reset();
    decidedSampleRate->reset();
    using AudioFormatType = ::aidl::android::media::audio::common::AudioFormatType;
    if (profiles.empty() || requestedFormat.type != AudioFormatType::PCM) {
        return nullptr;
    }

    std::vector<const AudioProfile*> candidates;
    for (const auto& profile : profiles) {
        if (profile.format == requestedFormat) {
            candidates.push_back(&profile);
        }
    }
    if (candidates.empty()) {
        for (const auto& profile : profiles) {
            if (profile.format.type == AudioFormatType::PCM) {
                candidates.push_back(&profile);
            }
        }
    }
    if (candidates.empty()) {
        return nullptr;
    }

    if (requestedChannelMask.has_value()) {
        const bool alreadySupported =
                std::any_of(candidates.begin(), candidates.end(), [&](const auto* profile) {
                    return std::find(profile->channelMasks.begin(), profile->channelMasks.end(),
                                     requestedChannelMask.value()) !=
                           profile->channelMasks.end();
                });
        AudioChannelLayout decided;
        if (alreadySupported) {
            decided = requestedChannelMask.value();
        } else {
            std::vector<AudioChannelLayout> allMasks;
            for (const auto* profile : candidates) {
                allMasks.insert(allMasks.end(), profile->channelMasks.begin(),
                                profile->channelMasks.end());
            }
            decided = pickNearestChannelMask(allMasks, requestedChannelMask.value());
        }
        *decidedChannelMask = decided;
        std::vector<const AudioProfile*> narrowed;
        for (const auto* profile : candidates) {
            if (std::find(profile->channelMasks.begin(), profile->channelMasks.end(), decided) !=
                profile->channelMasks.end()) {
                narrowed.push_back(profile);
            }
        }
        candidates = std::move(narrowed);
    }

    if (requestedSampleRate.has_value()) {
        const int32_t requestedRate = requestedSampleRate.value().value;
        const bool alreadySupported =
                std::any_of(candidates.begin(), candidates.end(), [&](const auto* profile) {
                    return std::find(profile->sampleRates.begin(), profile->sampleRates.end(),
                                     requestedRate) != profile->sampleRates.end();
                });
        int32_t decided;
        if (alreadySupported) {
            decided = requestedRate;
        } else {
            std::vector<int32_t> allRates;
            for (const auto* profile : candidates) {
                allRates.insert(allRates.end(), profile->sampleRates.begin(),
                                profile->sampleRates.end());
            }
            decided = pickNearestSampleRate(allRates, requestedRate);
        }
        Int decidedInt;
        decidedInt.value = decided;
        *decidedSampleRate = decidedInt;
        std::vector<const AudioProfile*> narrowed;
        for (const auto* profile : candidates) {
            if (std::find(profile->sampleRates.begin(), profile->sampleRates.end(), decided) !=
                profile->sampleRates.end()) {
                narrowed.push_back(profile);
            }
        }
        candidates = std::move(narrowed);
    }

    // Guaranteed non-empty: each narrowing step above only substitutes/filters to a
    // value that some profile still in `candidates` actually offers.
    return candidates.front();
}

bool isOutputAudioDevice(const AudioDevice& device) noexcept {
    if (device.type.type >= AudioDeviceType::OUT_DEFAULT) {
        return true;
    }
    return false;
}

bool isTelephonyRXDevice(const AudioDevice& device) noexcept {
    return device.type.type == AudioDeviceType::IN_TELEPHONY_RX;
};

bool isTelephonyTXDevice(const AudioDevice& device) noexcept {
    return device.type.type == AudioDeviceType::OUT_TELEPHONY_TX;
};

bool isBluetoothSCODevice(const AudioDevice& device) noexcept {
    return (device.type.connection == AudioDeviceDescription::CONNECTION_BT_SCO);
}

bool isBluetoothLEDevice(const AudioDevice& device) noexcept {
    return (device.type.connection == AudioDeviceDescription::CONNECTION_BT_LE);
}

bool isBluetoothLETXDevice(const AudioDevice& device) noexcept {
    return (device.type.type == AudioDeviceType::IN_HEADSET &&
            device.type.connection == AudioDeviceDescription::CONNECTION_BT_LE);
}

bool isBluetoothDevice(const AudioDevice& device) noexcept {
    return (device.type.connection == AudioDeviceDescription::CONNECTION_BT_A2DP ||
            device.type.connection == AudioDeviceDescription::CONNECTION_BT_LE ||
            device.type.connection == AudioDeviceDescription::CONNECTION_BT_SCO);
}

bool hasBluetoothDevice(const std::vector<AudioDevice>& devices) noexcept {
    auto itr = std::find_if(devices.cbegin(), devices.cend(), isBluetoothDevice);
    return itr != devices.cend();
}

bool isBluetoothA2dpDevice(const AudioDevice& device) noexcept {
    return (device.type.connection == AudioDeviceDescription::CONNECTION_BT_A2DP);
}

bool isBluetoothA2dpTXDevice(const AudioDevice& device) noexcept {
    return (device.type.type == AudioDeviceType::IN_DEVICE &&
            device.type.connection == AudioDeviceDescription::CONNECTION_BT_A2DP);
}

bool hasBluetoothLEDevice(const std::vector<AudioDevice>& devices) noexcept {
    auto itr = std::find_if(devices.cbegin(), devices.cend(), isBluetoothLEDevice);
    return itr != devices.cend();
}

bool hasBluetoothA2dpDevice(const std::vector<AudioDevice>& devices) noexcept {
    auto itr = std::find_if(devices.cbegin(), devices.cend(), isBluetoothA2dpDevice);
    return itr != devices.cend();
}

bool isBluetoothLEBroadcastDevice(const AudioDevice& device) noexcept {
    return (device.type.type ==  AudioDeviceType::OUT_BROADCAST &&
            device.type.connection == AudioDeviceDescription::CONNECTION_BT_LE);
}

bool hasInputMMapFlag(const AudioIoFlags& ioFlags) noexcept {
    if (ioFlags.getTag() == AudioIoFlags::Tag::input) {
        constexpr auto inputMMapFlag = static_cast<int32_t>(
            1 << static_cast<int32_t>(AudioInputFlags::MMAP_NOIRQ));
        return ((inputMMapFlag & ioFlags.get<AudioIoFlags::Tag::input>()) != 0);
    }
    return false;
}

bool hasOutputMMapFlag(const AudioIoFlags& ioFlags) noexcept {
    if (ioFlags.getTag() == AudioIoFlags::Tag::output) {
        constexpr auto outputMMapFlag = static_cast<int32_t>(
            1 << static_cast<int32_t>(AudioOutputFlags::MMAP_NOIRQ));
        return ((outputMMapFlag & ioFlags.get<AudioIoFlags::Tag::output>()) !=
                0);
    }
    return false;
}

bool hasMMapFlagsEnabled(const AudioIoFlags& ioFlags) noexcept {
    return (hasInputMMapFlag(ioFlags) || hasOutputMMapFlag(ioFlags));
}

bool isInputAFEProxyDevice(const AudioDevice& device) noexcept {
    return device.type.type == AudioDeviceType::IN_AFE_PROXY;
}

bool isIPDevice(const AudioDevice& d) noexcept {
    return isIPInDevice(d) || isIPOutDevice(d);
}

bool isIPInDevice(const AudioDevice& d) noexcept {
    if(d.type.type == AudioDeviceType::IN_DEVICE &&
       d.type.connection == AudioDeviceDescription::CONNECTION_IP_V4) {
        return true;
    }
    return false;
}

bool isIPOutDevice(const AudioDevice& d) noexcept {
    if(d.type.type == AudioDeviceType::OUT_DEVICE &&
       d.type.connection == AudioDeviceDescription::CONNECTION_IP_V4) {
        return true;
    }
    return false;
}

bool isOutputSpeakerEarpiece(const AudioDevice& d) noexcept {
    if (d.type.type == AudioDeviceType::OUT_SPEAKER_EARPIECE) {
        return true;
    }
    return false;
}

bool hasOutputSpeakerEarpiece(const std::vector<AudioDevice>& devices) noexcept {
    auto itr = std::find_if(devices.cbegin(), devices.cend(), isOutputSpeakerEarpiece);
    return itr != devices.cend();
}

bool isHdmiDevice(const AudioDevice& d) noexcept {
    if (d.type.connection == AudioDeviceDescription::CONNECTION_HDMI) {
        return true;
    }
    return false;
}

bool isOutputDevice(const AudioDevice& d) noexcept {
    if (d.type.type >= AudioDeviceType::OUT_DEFAULT) {
        return true;
    }
    return false;
}

bool isInputDevice(const AudioDevice& d) noexcept {
    if (d.type.type < AudioDeviceType::OUT_DEFAULT) {
        return true;
    }
    return false;
}

bool isValidAlsaAddr(const std::vector<int>& alsaAddress) noexcept {
    if (alsaAddress.size() != 2 || alsaAddress[0] < 0 || alsaAddress[1] < 0) {
        LOG(ERROR) << __func__
                   << ": malformed alsa address: "
                   << ::android::internal::ToString(alsaAddress);
        return false;
    }
    return true;
}

bool isUsbDevice(const AudioDevice& d) noexcept {
    if (d.type.connection == AudioDeviceDescription::CONNECTION_USB) {
        return true;
    }
    return false;
}

bool hasOutputDirectFlag(const AudioIoFlags& ioFlags) noexcept {
    if (ioFlags.getTag() == AudioIoFlags::Tag::output) {
        constexpr auto directFlag =
                static_cast<int32_t>(1 << static_cast<int32_t>(AudioOutputFlags::DIRECT));
        return ((directFlag & ioFlags.get<AudioIoFlags::Tag::output>()) != 0);
    }
    return false;
}

bool hasInputRawFlag(const AudioIoFlags& ioFlags) noexcept {
    if (ioFlags.getTag() == AudioIoFlags::Tag::input) {
        constexpr auto rawFlag =
                static_cast<int32_t>(1 << static_cast<int32_t>(AudioInputFlags::RAW));
        return ((rawFlag & ioFlags.get<AudioIoFlags::Tag::input>()) != 0);
    }
    return false;
}

bool hasOutputRawFlag(const AudioIoFlags& ioFlags) noexcept {
    if (ioFlags.getTag() == AudioIoFlags::Tag::output) {
        constexpr auto rawFlag =
                static_cast<int32_t>(1 << static_cast<int32_t>(AudioOutputFlags::RAW));
        return ((rawFlag & ioFlags.get<AudioIoFlags::Tag::output>()) != 0);
    }
    return false;
}

bool hasOutputVoipRxFlag(const AudioIoFlags& ioFlags) noexcept {
    if (ioFlags.getTag() == AudioIoFlags::Tag::output) {
        constexpr auto voipRxFlag =
                static_cast<int32_t>(1 << static_cast<int32_t>(AudioOutputFlags::VOIP_RX));
        return ((voipRxFlag & ioFlags.get<AudioIoFlags::Tag::output>()) != 0);
    }
    return false;
}

bool hasOutputDeepBufferFlag(const AudioIoFlags& ioFlags) noexcept {
     if (ioFlags.getTag() == AudioIoFlags::Tag::output) {
         constexpr auto DeepBufferRxFlag =
                 static_cast<int32_t>(1 << static_cast<int32_t>(AudioOutputFlags::DEEP_BUFFER));
         return ((DeepBufferRxFlag & ioFlags.get<AudioIoFlags::Tag::output>()) != 0);
     }
     return false;
}

bool hasOutputCompressOffloadFlag(const AudioIoFlags& ioFlags) noexcept {
    if (ioFlags.getTag() == AudioIoFlags::Tag::output) {
        constexpr auto compressOffloadFlag =
                static_cast<int32_t>(1 << static_cast<int32_t>(AudioOutputFlags::COMPRESS_OFFLOAD));
        return ((compressOffloadFlag & ioFlags.get<AudioIoFlags::Tag::output>()) != 0);
    }
    return false;
}

bool hasOutputCompressOffloadFlag(const AudioPortConfig& portConfig) noexcept {
    if (!portConfig.flags.has_value()) return false;
    return hasOutputCompressOffloadFlag(portConfig.flags.value());
}

bool hasInputHotwordFlag(const AudioIoFlags& ioFlags) noexcept {
    if (ioFlags.getTag() == AudioIoFlags::Tag::input) {
        constexpr auto hotwordFlag =
                static_cast<int32_t>(1 << static_cast<int32_t>(AudioInputFlags::HW_HOTWORD));
        return ((hotwordFlag & ioFlags.get<AudioIoFlags::Tag::input>()) != 0);
    }
    return false;
}

std::optional<AudioSource> getAudioSource(const AudioPortConfig& mixPortconfig) noexcept {
    if (mixPortconfig.ext.getTag() != AudioPortExt::Tag::mix) {
        LOG(ERROR) << __func__ << ": not a mix port, " << mixPortconfig.toString();
        return std::nullopt;
    }
    if (mixPortconfig.ext.get<AudioPortExt::Tag::mix>().usecase.getTag() !=
        AudioPortMixExtUseCase::Tag::source) {
        LOG(ERROR) << __func__ << ": no source provided, " << mixPortconfig.toString();
        return std::nullopt;
    }
    return mixPortconfig.ext.get<AudioPortExt::Tag::mix>()
            .usecase.get<AudioPortMixExtUseCase::Tag::source>();
}

std::optional<int32_t> getSampleRate(const AudioPortConfig& portConfig) noexcept {
    if (portConfig.sampleRate) {
        return portConfig.sampleRate.value().value;
    }
    LOG(ERROR) << __func__ << ": no sample rate in port config " << portConfig.toString();
    return std::nullopt;
}

std::vector<int32_t> getActiveInputMixPortConfigIds(
        const std::vector<AudioPortConfig>& activePortConfigs) {
    std::vector<int32_t> result;
    for (const auto& activePortConfig : activePortConfigs) {
        if (isInputMixPortConfig(activePortConfig)) {
            result.emplace_back(activePortConfig.id);
        }
    }
    return result;
}

int64_t getInt64FromString(const std::string& s) noexcept {
    // Todo handle actual value 0
    return static_cast<int64_t>(strtol(s.c_str(), nullptr, 10));
}

float getFloatFromString(const std::string& s) noexcept {
    // Todo handle actual value 0
    return strtof(s.c_str(), nullptr);
}

bool getBoolFromString(const std::string& s) noexcept {
    return (s == "true");
}

bool setParameter(const VString& parcel, VendorParameter& parameter) noexcept {
    if (parameter.ext.setParcelable(parcel) != android::OK) {
        LOG(ERROR) << __func__ << ": failed to set parcel for " << parameter.id;
        return false;
    }
    return true;
}

VendorParameter makeVendorParameter(const std::string& id, const std::string& value) {
    VString parcel;
    parcel.value = value;
    VendorParameter param;
    param.id = id;
    if (param.ext.setParcelable(parcel) != android::OK) {
        LOG(ERROR) << __func__ << ": failed to set parcel for " << param.id;
    }
    return param;
}

std::string makeParamValue(bool const& isTrue) noexcept {
    return isTrue ? "true" : "false";
}


::aidl::android::media::audio::common::AudioUuid stringToUuid(const char* str) {
    ::aidl::android::media::audio::common::AudioUuid uuid{};
    uint32_t tmp[10];
    if (!str || sscanf(str, "%08x-%04x-%04x-%04x-%02x%02x%02x%02x%02x%02x", tmp,
                       tmp + 1, tmp + 2, tmp + 3, tmp + 4, tmp + 5, tmp + 6,
                       tmp + 7, tmp + 8, tmp + 9) < 10) {
      return uuid;
    }

    uuid.timeLow = (uint32_t)tmp[0];
    uuid.timeMid = (uint16_t)tmp[1];
    uuid.timeHiAndVersion = (uint16_t)tmp[2];
    uuid.clockSeq = (uint16_t)tmp[3];
    uuid.node.insert(uuid.node.end(), {(uint8_t)tmp[4], (uint8_t)tmp[5], (uint8_t)tmp[6],
                                       (uint8_t)tmp[7], (uint8_t)tmp[8], (uint8_t)tmp[9]});
    return uuid;
}


size_t getChannelCount(const AudioChannelLayout& layout, int32_t mask) noexcept {
    using Tag = AudioChannelLayout::Tag;
    switch (layout.getTag()) {
        case Tag::none:
            return 0;
        case Tag::invalid:
            return 0;
        case Tag::indexMask:
            return __builtin_popcount(layout.get<Tag::indexMask>() & mask);
        case Tag::layoutMask:
            return __builtin_popcount(layout.get<Tag::layoutMask>() & mask);
        case Tag::voiceMask:
            return __builtin_popcount(layout.get<Tag::voiceMask>() & mask);
#if MEDIA_AUDIO_COMMON_TYPES_VERSION >= 5
        case Tag::acnMask:
            return layout.get<Tag::acnMask>() & AudioChannelLayout::ACN_CHANNEL_COUNT_BIT_MASK;
#endif
    }
    return 0;
}

constexpr bool isValidAudioMimeType(std::string_view mimeType) noexcept {
    constexpr std::string_view audioPrefix = "audio/";
    return mimeType.starts_with(audioPrefix) && mimeType.size() > audioPrefix.size();
}

bool isValidMetadataVendorExtension(const std::string& tag) noexcept {
    // Cap length: an unbounded tag could exploit thread stack/scan cost.
    constexpr size_t kMaxTagLength = 100;
    // Per SourceMetadata.tags: prefix "VX_", vendor namespace >= 3 chars.
    constexpr std::string_view kVendorPrefix = "VX_";
    constexpr size_t kMinNamespaceLength = 3;

    return tag.size() <= kMaxTagLength && tag.starts_with(kVendorPrefix) &&
           tag.size() - kVendorPrefix.size() >= kMinNamespaceLength;
}

bool isValidRecordTrackMetadataTag(const std::string& tag) noexcept {
    const std::string kQCOMVendorPrefix = "VX_QCOM";
    return tag.starts_with(kQCOMVendorPrefix);
}

bool isValidRecordTrackMetadata(const RecordTrackMetadata& recordTrackMetadata) noexcept {
    return std::ranges::all_of(recordTrackMetadata.tags, isValidMetadataVendorExtension);
}

bool isValidSinkMetadata(const SinkMetadata& sinkMetadata) noexcept {
    return std::ranges::all_of(sinkMetadata.tracks, isValidRecordTrackMetadata);
}

bool isValidPlaybackTrackMetadataTag(const std::string& tag) noexcept {
    const std::string kQCOMVendorPrefix = "VX_QCOM";
    return tag.starts_with(kQCOMVendorPrefix);
}

bool isValidPlaybackTrackMetadata(const PlaybackTrackMetadata& playbackTrackMetadata) noexcept {
#if AUDIO_CORE_VERSION >= 4
    const bool isOk =
            (playbackTrackMetadata.codecProvenance)
                    ? (playbackTrackMetadata.codecProvenance.value().empty() ||
                       isValidAudioMimeType(playbackTrackMetadata.codecProvenance.value()))
                    : true;
#else
    const bool isOk = true;
#endif
    return isOk && std::ranges::all_of(playbackTrackMetadata.tags, isValidMetadataVendorExtension);
}

bool isValidSourceMetadata(const SourceMetadata& sourceMetadata) noexcept {
    return std::ranges::all_of(sourceMetadata.tracks, isValidPlaybackTrackMetadata);
}



bool isNoneDevice(const AudioDevice& d) noexcept {
    return d.type.type == AudioDeviceType::NONE;
}

bool hasNoneDevice(const std::vector<AudioDevice>& devices) noexcept {
    return std::ranges::any_of(devices, isNoneDevice);
}

} // namespace qti::audio::core
