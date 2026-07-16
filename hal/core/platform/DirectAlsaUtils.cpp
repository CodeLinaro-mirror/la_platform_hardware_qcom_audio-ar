/*
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#define LOG_TAG "AHAL_DirectAlsa_QTI"

#include "DirectAlsaUtils.h"

#include <aidl/android/media/audio/common/AudioChannelLayout.h>
#include <aidl/android/media/audio/common/AudioFormatDescription.h>
#include <aidl/android/media/audio/common/AudioFormatType.h>
#include <aidl/android/media/audio/common/PcmType.h>
#include <android-base/logging.h>
#include <fcntl.h>
#include <sound/asound.h>
#include <sound/tlv.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cerrno>
#include <chrono>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <limits>
#include <optional>
#include <thread>
#include <unordered_map>
#include <vector>

namespace qti::audio::core::alsa::internal {

using ::aidl::android::media::audio::common::AudioChannelLayout;
using ::aidl::android::media::audio::common::AudioFormatDescription;
using ::aidl::android::media::audio::common::AudioFormatType;
using ::aidl::android::media::audio::common::AudioProfile;
using ::aidl::android::media::audio::common::PcmType;

constexpr unsigned int kMaxSupportedChannels = 30;
constexpr size_t kAlsaNodePathMaxLength = 64;
constexpr unsigned int kBitsPerMaskWord = sizeof(unsigned int) * CHAR_BIT;
constexpr char kAlsaPlaybackNodeSuffix = 'p';
constexpr char kAlsaCaptureNodeSuffix = 'c';

// Maps a single ALSA channel position (SNDRV_CHMAP_*) to the corresponding
// AIDL AudioChannelLayout bit. Returns std::nullopt for positions that have
// no AIDL equivalent (UNKNOWN, NA, MONO, etc.), signalling a fallback to indexMask.
static std::optional<int32_t> alsaChPosToAidlBit(unsigned int pos) {
    // Lookup table: SNDRV_CHMAP_* position value -> AIDL AudioChannelLayout bit.
    // Positions not listed here (UNKNOWN, NA, MONO, and any future kernel additions
    // not yet mapped) are treated as unmapped and trigger an indexMask fallback.
    switch (pos) {
        case SNDRV_CHMAP_FL:
            return AudioChannelLayout::CHANNEL_FRONT_LEFT;
        case SNDRV_CHMAP_FR:
            return AudioChannelLayout::CHANNEL_FRONT_RIGHT;
        case SNDRV_CHMAP_FC:
            return AudioChannelLayout::CHANNEL_FRONT_CENTER;
        case SNDRV_CHMAP_LFE:
            return AudioChannelLayout::CHANNEL_LOW_FREQUENCY;
        case SNDRV_CHMAP_RL:
            return AudioChannelLayout::CHANNEL_BACK_LEFT;
        case SNDRV_CHMAP_RR:
            return AudioChannelLayout::CHANNEL_BACK_RIGHT;
        case SNDRV_CHMAP_FLC:
            return AudioChannelLayout::CHANNEL_FRONT_LEFT_OF_CENTER;
        case SNDRV_CHMAP_FRC:
            return AudioChannelLayout::CHANNEL_FRONT_RIGHT_OF_CENTER;
        case SNDRV_CHMAP_RC:
            return AudioChannelLayout::CHANNEL_BACK_CENTER;
        case SNDRV_CHMAP_SL:
            return AudioChannelLayout::CHANNEL_SIDE_LEFT;
        case SNDRV_CHMAP_SR:
            return AudioChannelLayout::CHANNEL_SIDE_RIGHT;
        case SNDRV_CHMAP_TC:
            return AudioChannelLayout::CHANNEL_TOP_CENTER;
        case SNDRV_CHMAP_TFL:
            return AudioChannelLayout::CHANNEL_TOP_FRONT_LEFT;
        case SNDRV_CHMAP_TFR:
            return AudioChannelLayout::CHANNEL_TOP_FRONT_RIGHT;
        case SNDRV_CHMAP_TFC:
            return AudioChannelLayout::CHANNEL_TOP_FRONT_CENTER;
        case SNDRV_CHMAP_TRL:
            return AudioChannelLayout::CHANNEL_TOP_BACK_LEFT;
        case SNDRV_CHMAP_TRR:
            return AudioChannelLayout::CHANNEL_TOP_BACK_RIGHT;
        case SNDRV_CHMAP_TRC:
            return AudioChannelLayout::CHANNEL_TOP_BACK_CENTER;
        case SNDRV_CHMAP_LLFE:
            return AudioChannelLayout::CHANNEL_LOW_FREQUENCY_2;
        case SNDRV_CHMAP_TSL:
            return AudioChannelLayout::CHANNEL_TOP_SIDE_LEFT;
        case SNDRV_CHMAP_TSR:
            return AudioChannelLayout::CHANNEL_TOP_SIDE_RIGHT;
        case SNDRV_CHMAP_BC:
            return AudioChannelLayout::CHANNEL_BOTTOM_FRONT_CENTER;
        case SNDRV_CHMAP_BLC:
            return AudioChannelLayout::CHANNEL_BOTTOM_FRONT_LEFT;
        case SNDRV_CHMAP_BRC:
            return AudioChannelLayout::CHANNEL_BOTTOM_FRONT_RIGHT;
        default:
            return std::nullopt;
    }
}

static bool makeAlsaPcmDeviceNodePath(std::array<char, kAlsaNodePathMaxLength>& node,
                                      const int card, const int device,
                                      const char directionSuffix) {
    const int nodeLength = std::snprintf(node.data(), node.size(), "/dev/snd/pcmC%dD%d%c", card,
                                         device, directionSuffix);
    return nodeLength > 0 && static_cast<size_t>(nodeLength) < node.size();
}

static bool pathExistsWithRetry(const char* path, const int retryCount,
                                const std::chrono::milliseconds retryDelay) {
    const int maxAttempts = retryCount + 1;
    for (int attempt = 0; attempt < maxAttempts; ++attempt) {
        std::error_code errorCode;
        if (std::filesystem::exists(path, errorCode)) {
            return true;
        }
        if (attempt + 1 < maxAttempts) {
            std::this_thread::sleep_for(retryDelay);
        }
    }
    return false;
}

bool isAlsaCardAvailable(const int card, const int device, const bool isOutputDirection,
                         const bool retryOnHotplugRace) {
    constexpr int kAvailabilityRetryCount = 3;
    constexpr auto kAvailabilityRetryDelay = std::chrono::milliseconds(5);

    if (card < 0 || device < 0) {
        return false;
    }

    std::array<char, kAlsaNodePathMaxLength> node;
    if (!makeAlsaPcmDeviceNodePath(
                node, card, device,
                isOutputDirection ? kAlsaPlaybackNodeSuffix : kAlsaCaptureNodeSuffix)) {
        return false;
    }

    return pathExistsWithRetry(node.data(), retryOnHotplugRace ? kAvailabilityRetryCount : 0,
                               kAvailabilityRetryDelay);
}

class AlsaDeviceScopedFd {
  public:
    explicit AlsaDeviceScopedFd(int fd) noexcept : mFdNum(fd) {}
    ~AlsaDeviceScopedFd() noexcept {
        if (isValid()) {
            close(mFdNum);
        }
    }

    AlsaDeviceScopedFd(const AlsaDeviceScopedFd&) = delete;
    AlsaDeviceScopedFd& operator=(const AlsaDeviceScopedFd&) = delete;

    int get() const noexcept { return mFdNum; }
    bool isValid() const noexcept { return mFdNum >= 0; }

  private:
    int mFdNum;
};

// Queries all channel maps advertised by the ALSA PCM device using
// SNDRV_CTL_IOCTL_TLV_READ on the associated control node.
// Returns a map keyed by channel count, where each value is the list of AIDL
// layoutMask channel layouts the device reports for that count. Returns an empty
// map if the ioctl is unsupported or the driver does not implement channel maps
// (silent fallback to indexMask).
static std::unordered_map<unsigned int, std::vector<AudioChannelLayout>> queryAlsaChannelMaps(
        int validCard, int validDevice, const bool isOutputDirection) {
    constexpr size_t kAlsaTlvHeaderWords = sizeof(snd_ctl_tlv) / sizeof(unsigned int);
    constexpr size_t kAlsaTlvHeaderBytes = kAlsaTlvHeaderWords * sizeof(unsigned int);
    constexpr size_t kAlsaChMapTlvPayloadCapacityWords = 2048;
    constexpr size_t kAlsaChMapTlvPayloadCapacityBytes =
            kAlsaChMapTlvPayloadCapacityWords * sizeof(unsigned int);
    constexpr size_t kAlsaChMapTlvBufferWords =
            kAlsaChMapTlvPayloadCapacityWords + kAlsaTlvHeaderWords;
    constexpr size_t kAlsaChMapPositionBytes = sizeof(unsigned int);
    constexpr unsigned int kDefaultAlsaSubdevice = 0;

    std::unordered_map<unsigned int, std::vector<AudioChannelLayout>> chmaps;

    std::array<char, kAlsaNodePathMaxLength> node;
    const int nodeLength =
            std::snprintf(node.data(), node.size(), "/dev/snd/controlC%d", validCard);
    const bool validControlNodePath =
            nodeLength > 0 && static_cast<size_t>(nodeLength) < node.size();
    CHECK(validControlNodePath)
            << __func__ << ": snprintf failed for control node";
    if (!validControlNodePath) {
        return chmaps;
    }

    const AlsaDeviceScopedFd ctlFd(open(node.data(), O_RDWR | O_NONBLOCK | O_CLOEXEC));
    if (!ctlFd.isValid()) {
        return chmaps;  // Control node unavailable
    }

    snd_ctl_elem_info elemInfo;
    std::memset(&elemInfo, 0, sizeof(elemInfo));
    elemInfo.id.iface = SNDRV_CTL_ELEM_IFACE_PCM;
    elemInfo.id.device = validDevice;
    elemInfo.id.subdevice = kDefaultAlsaSubdevice;
    const char* channelMapControlName =
            isOutputDirection ? "Playback Channel Map" : "Capture Channel Map";
    const int controlNameLength =
            std::snprintf(reinterpret_cast<char*>(elemInfo.id.name), sizeof(elemInfo.id.name), "%s",
                          channelMapControlName);
    const bool validControlName =
            controlNameLength > 0 &&
            static_cast<size_t>(controlNameLength) < sizeof(elemInfo.id.name);
    CHECK(validControlName)
            << __func__ << ": snprintf failed for channel map control name";
    if (!validControlName) {
        return chmaps;
    }

    if (ioctl(ctlFd.get(), SNDRV_CTL_IOCTL_ELEM_INFO, &elemInfo) < 0) {
        return chmaps;  // Channel map control not present
    }

    std::array<unsigned int, kAlsaChMapTlvBufferWords> tlvBuffer;
    std::memset(tlvBuffer.data(), 0, sizeof(tlvBuffer));
    snd_ctl_tlv* tlv = reinterpret_cast<snd_ctl_tlv*>(tlvBuffer.data());
    tlv->numid = elemInfo.id.numid;
    tlv->length = kAlsaChMapTlvPayloadCapacityBytes;

    if (ioctl(ctlFd.get(), SNDRV_CTL_IOCTL_TLV_READ, tlv) < 0) {
        return chmaps;  // Failed to read TLV
    }

    const unsigned int* payload = tlv->tlv;
    const size_t payloadBytes =
            std::min(static_cast<size_t>(tlv->length), kAlsaChMapTlvPayloadCapacityBytes);

    auto isAlignedToWord = [](const size_t bytes) { return bytes % sizeof(unsigned int) == 0; };

    auto isValidTlvBlock = [&](const unsigned int* tlvBlock, const size_t availableBytes,
                               const char* context) {
        if (availableBytes < kAlsaTlvHeaderBytes) {
            LOG(WARNING) << __func__ << ": malformed ALSA channel-map TLV in " << context
                         << ": availableBytes=" << availableBytes
                         << " headerBytes=" << kAlsaTlvHeaderBytes;
            return false;
        }

        const size_t blockPayloadBytes = tlvBlock[SNDRV_CTL_TLVO_LEN];
        if (!isAlignedToWord(blockPayloadBytes)) {
            LOG(WARNING) << __func__ << ": malformed ALSA channel-map TLV in " << context
                         << ": unaligned payloadBytes=" << blockPayloadBytes;
            return false;
        }
        if (blockPayloadBytes > availableBytes - kAlsaTlvHeaderBytes) {
            LOG(WARNING) << __func__ << ": malformed ALSA channel-map TLV in " << context
                         << ": payloadBytes=" << blockPayloadBytes
                         << " availableBytes=" << availableBytes;
            return false;
        }
        return true;
    };

    if (!isValidTlvBlock(payload, payloadBytes, "top-level block")) {
        return chmaps;
    }

    const unsigned int type = payload[SNDRV_CTL_TLVO_TYPE];
    const size_t size = payload[SNDRV_CTL_TLVO_LEN];

    auto processChmapTlv = [&](const unsigned int* tlvBlock, const size_t availableBytes) {
        if (!isValidTlvBlock(tlvBlock, availableBytes, "channel-map block")) {
            return;
        }

        const unsigned int blockType = tlvBlock[SNDRV_CTL_TLVO_TYPE];
        const size_t blockPayloadBytes = tlvBlock[SNDRV_CTL_TLVO_LEN];
        if (blockType < SNDRV_CTL_TLVT_CHMAP_FIXED || blockType > SNDRV_CTL_TLVT_CHMAP_PAIRED) {
            return;
        }
        if (blockPayloadBytes % kAlsaChMapPositionBytes != 0) {
            LOG(WARNING) << __func__
                         << ": malformed ALSA channel-map TLV: payloadBytes=" << blockPayloadBytes
                         << " positionBytes=" << kAlsaChMapPositionBytes;
            return;
        }

        const size_t channels = blockPayloadBytes / kAlsaChMapPositionBytes;
        if (channels == 0 || channels > kMaxSupportedChannels) {
            LOG(WARNING) << __func__ << ": malformed ALSA channel-map TLV: channels=" << channels
                         << " maxSupportedChannels=" << kMaxSupportedChannels;
            return;
        }

        const unsigned int* pos = tlvBlock + kAlsaTlvHeaderWords;
        int32_t layoutBitmask = 0;
        bool mappedAll = true;

        for (size_t i = 0; i < channels; ++i) {
            auto bit = alsaChPosToAidlBit(pos[i]);
            if (!bit) {
                mappedAll = false;
                break;
            }
            layoutBitmask |= *bit;
        }

        if (mappedAll && layoutBitmask != 0) {
            auto layout =
                    AudioChannelLayout::make<AudioChannelLayout::Tag::layoutMask>(layoutBitmask);
            auto& layouts = chmaps[channels];
            if (std::ranges::find(layouts, layout) == layouts.end()) {
                layouts.push_back(layout);
            }
        }
    };

    if (type == SNDRV_CTL_TLVT_CONTAINER) {
        const unsigned int* inner = payload + kAlsaTlvHeaderWords;
        size_t remainingBytes = size;
        while (remainingBytes > 0) {
            if (!isValidTlvBlock(inner, remainingBytes, "container block")) {
                return chmaps;
            }

            const size_t innerSize = inner[SNDRV_CTL_TLVO_LEN];
            const size_t innerTotalBytes = kAlsaTlvHeaderBytes + innerSize;
            processChmapTlv(inner, innerTotalBytes);
            inner += innerTotalBytes / sizeof(unsigned int);
            remainingBytes -= innerTotalBytes;
        }
    } else {
        processChmapTlv(payload, kAlsaTlvHeaderBytes + size);
    }

    return chmaps;
}

static snd_mask& paramMask(snd_pcm_hw_params& params, int param) {
    CHECK(param >= SNDRV_PCM_HW_PARAM_FIRST_MASK && param <= SNDRV_PCM_HW_PARAM_LAST_MASK)
            << "paramMask: param " << param << " out of range";
    return params.masks[param - SNDRV_PCM_HW_PARAM_FIRST_MASK];
}

static const snd_mask& paramMask(const snd_pcm_hw_params& params, int param) {
    CHECK(param >= SNDRV_PCM_HW_PARAM_FIRST_MASK && param <= SNDRV_PCM_HW_PARAM_LAST_MASK)
            << "paramMask: param " << param << " out of range";
    return params.masks[param - SNDRV_PCM_HW_PARAM_FIRST_MASK];
}

static snd_interval& paramInterval(snd_pcm_hw_params& params, int param) {
    CHECK(param >= SNDRV_PCM_HW_PARAM_FIRST_INTERVAL && param <= SNDRV_PCM_HW_PARAM_LAST_INTERVAL)
            << "paramInterval: param " << param << " out of range";
    return params.intervals[param - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL];
}

static const snd_interval& paramInterval(const snd_pcm_hw_params& params, int param) {
    CHECK(param >= SNDRV_PCM_HW_PARAM_FIRST_INTERVAL && param <= SNDRV_PCM_HW_PARAM_LAST_INTERVAL)
            << "paramInterval: param " << param << " out of range";
    return params.intervals[param - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL];
}

static void initHwParams(snd_pcm_hw_params& params) {
    std::memset(&params, 0, sizeof(params));

    for (int param = SNDRV_PCM_HW_PARAM_FIRST_MASK; param <= SNDRV_PCM_HW_PARAM_LAST_MASK;
         ++param) {
        snd_mask& mask = paramMask(params, param);
        for (auto& bitset : mask.bits) {
            bitset = ~0U;
        }
    }

    for (int param = SNDRV_PCM_HW_PARAM_FIRST_INTERVAL; param <= SNDRV_PCM_HW_PARAM_LAST_INTERVAL;
         ++param) {
        snd_interval& interval = paramInterval(params, param);
        interval.min = 0;
        interval.max = ~0U;
    }

    params.rmask = ~0U;
    params.cmask = 0;
    params.info = ~0U;
}

static bool maskHasBit(const snd_mask& mask, unsigned int bit) {
    return bit < SNDRV_MASK_MAX &&
           (mask.bits[bit / kBitsPerMaskWord] & (1U << (bit % kBitsPerMaskWord))) != 0;
}

static bool intervalIsEmpty(const snd_interval& interval) {
    return interval.empty || interval.min > interval.max ||
           (interval.min == interval.max && (interval.openmin || interval.openmax));
}

static bool intervalContains(const snd_interval& interval, unsigned int value) {
    if (intervalIsEmpty(interval) || value < interval.min || value > interval.max) {
        return false;
    }
    if ((value == interval.min && interval.openmin) ||
        (value == interval.max && interval.openmax)) {
        return false;
    }
    return true;
}

static void setMaskBit(snd_pcm_hw_params& params, int param, unsigned int bit) {
    snd_mask& mask = paramMask(params, param);
    std::memset(mask.bits, 0, sizeof(mask.bits));
    if (bit < SNDRV_MASK_MAX) {
        mask.bits[bit / kBitsPerMaskWord] = 1U << (bit % kBitsPerMaskWord);
    }
}

static void setIntervalExact(snd_pcm_hw_params& params, int param, unsigned int value) {
    snd_interval& interval = paramInterval(params, param);
    interval.min = value;
    interval.max = value;
    interval.openmin = 0;
    interval.openmax = 0;
    interval.integer = 1;
    interval.empty = 0;
}

static bool refine(int fd, snd_pcm_hw_params& params) {
    return ioctl(fd, SNDRV_PCM_IOCTL_HW_REFINE, &params) == 0;
}

static bool isProfileSupported(int fd, unsigned int alsaFormat, unsigned int channels,
                               unsigned int sampleRate) {
    snd_pcm_hw_params params;
    initHwParams(params);
    setMaskBit(params, SNDRV_PCM_HW_PARAM_FORMAT, alsaFormat);
    setIntervalExact(params, SNDRV_PCM_HW_PARAM_CHANNELS, channels);
    setIntervalExact(params, SNDRV_PCM_HW_PARAM_RATE, sampleRate);

    if (!refine(fd, params)) {
        return false;
    }

    return maskHasBit(paramMask(params, SNDRV_PCM_HW_PARAM_FORMAT), alsaFormat) &&
           intervalContains(paramInterval(params, SNDRV_PCM_HW_PARAM_CHANNELS), channels) &&
           intervalContains(paramInterval(params, SNDRV_PCM_HW_PARAM_RATE), sampleRate);
}

static int32_t indexMaskFromChannelCount(unsigned int channels) {
    if (channels == 0 || channels > kMaxSupportedChannels) {
        return 0;
    }
    return static_cast<int32_t>((1U << channels) - 1U);
}

static AudioChannelLayout makeIndexMask(unsigned int channels) {
    return AudioChannelLayout::make<AudioChannelLayout::Tag::indexMask>(
            indexMaskFromChannelCount(channels));
}

static std::optional<unsigned int> channelCountFromLayoutMask(
        const AudioChannelLayout& channelMask) {
    if (channelMask.getTag() != AudioChannelLayout::Tag::layoutMask) {
        return std::nullopt;
    }

    const int32_t layoutMask = channelMask.get<AudioChannelLayout::Tag::layoutMask>();
    if (layoutMask <= 0) {
        return std::nullopt;
    }

    return std::popcount(static_cast<uint32_t>(layoutMask));
}

static void appendIndexMasksForLayoutMasks(std::vector<AudioChannelLayout>& channelMasks) {
    const auto originalChannelMasks = channelMasks;
    for (const auto& channelMask : originalChannelMasks) {
        const auto channels = channelCountFromLayoutMask(channelMask);
        if (!channels) {
            continue;
        }

        const int32_t indexMask = indexMaskFromChannelCount(*channels);
        if (indexMask == 0) {
            continue;
        }

        const auto indexChannelMask =
                AudioChannelLayout::make<AudioChannelLayout::Tag::indexMask>(indexMask);
        if (std::ranges::find(channelMasks, indexChannelMask) == channelMasks.end()) {
            channelMasks.push_back(indexChannelMask);
        }
    }
}

static AudioFormatDescription makePcmFormatDescription(PcmType pcmType) {
    AudioFormatDescription description;
    description.type = AudioFormatType::PCM;
    description.pcm = pcmType;
    description.encoding.clear();
    return description;
}

static std::vector<unsigned int> makeCandidateSampleRates(const snd_interval& rateInterval) {
    constexpr size_t kExtraSampleRateCandidates = 2;
    constexpr auto kCandidateSampleRates = std::to_array<unsigned int>({
            /* If ALSA kernel supports sample rates, add here to query it for support check */
            8000,  11025, 12000,  16000,  22050,  24000,  32000,  44100,  48000,   64000,
            88200, 96000, 176400, 192000, 352800, 384000, 705600, 768000, 1536000,
    });

    std::vector<unsigned int> sampleRates;
    sampleRates.reserve(kCandidateSampleRates.size() + kExtraSampleRateCandidates);
    sampleRates.insert(sampleRates.end(), kCandidateSampleRates.begin(),
                       kCandidateSampleRates.end());
    sampleRates.push_back(rateInterval.min);
    sampleRates.push_back(rateInterval.max);

    std::ranges::sort(sampleRates);
    const auto duplicates = std::ranges::unique(sampleRates);
    sampleRates.erase(duplicates.begin(), duplicates.end());

    const auto unsupported = std::ranges::remove_if(sampleRates, [&rateInterval](const auto rate) {
        return !intervalContains(rateInterval, rate);
    });
    sampleRates.erase(unsupported.begin(), unsupported.end());

    return sampleRates;
}

template <typename T>
static void appendUnique(std::vector<T>& values, const T& value) {
    if (std::ranges::find(values, value) == values.end()) {
        values.push_back(value);
    }
}

struct ProfileAccumulator {
    PcmType pcmType;
    unsigned int channels;
    AudioProfile profile;
};

static AudioProfile& getOrCreateProfile(std::vector<ProfileAccumulator>& accumulators,
                                        PcmType pcmType, unsigned int channels,
                                        const std::vector<AudioChannelLayout>& layouts) {
    const auto profileIt =
            std::ranges::find_if(accumulators, [pcmType, channels](const auto& item) {
                return item.pcmType == pcmType && item.channels == channels;
            });

    if (profileIt != accumulators.end()) {
        return profileIt->profile;
    }

    auto& accumulator = accumulators.emplace_back(pcmType, channels, AudioProfile{});
    accumulator.profile.name.clear();
    accumulator.profile.format = makePcmFormatDescription(pcmType);

    if (!layouts.empty()) {
        accumulator.profile.channelMasks = layouts;
    } else {
        accumulator.profile.channelMasks.push_back(makeIndexMask(channels));
    }

    return accumulator.profile;
}

static bool canMergeProfiles(const AudioProfile& target, const AudioProfile& source) {
    return target.name == source.name && target.format == source.format &&
           target.sampleRates == source.sampleRates &&
           target.encapsulationType == source.encapsulationType;
}

static std::vector<AudioProfile> mergeProfilesWithSameSampleRates(
        std::vector<AudioProfile> profiles) {
    std::vector<AudioProfile> mergedProfiles;
    mergedProfiles.reserve(profiles.size());

    for (auto& profile : profiles) {
        const auto compatibleProfile =
                std::ranges::find_if(mergedProfiles, [&profile](const auto& mergedProfile) {
                    return canMergeProfiles(mergedProfile, profile);
                });

        if (compatibleProfile == mergedProfiles.end()) {
            mergedProfiles.push_back(std::move(profile));
            continue;
        }

        for (const auto& channelMask : profile.channelMasks) {
            appendUnique(compatibleProfile->channelMasks, channelMask);
        }
    }

    return mergedProfiles;
}

std::vector<AudioProfile> getHardwareSupportedProfiles(const int validCard, const int validDevice,
                                                       const bool isOutputDirection) {
    struct AlsaPcmFormatMap {
        unsigned int alsaFormat;
        PcmType pcmType;
    };
    constexpr auto kSupportedPcmFormats = std::to_array<AlsaPcmFormatMap>({
            /* If ALSA kernel has more formats, add here left and corresponding AIDL type */
            AlsaPcmFormatMap{SNDRV_PCM_FORMAT_U8, PcmType::UINT_8_BIT},
            AlsaPcmFormatMap{SNDRV_PCM_FORMAT_S16_LE, PcmType::INT_16_BIT},
            AlsaPcmFormatMap{SNDRV_PCM_FORMAT_S24_LE, PcmType::INT_24_BIT},
            AlsaPcmFormatMap{SNDRV_PCM_FORMAT_S24_3LE, PcmType::INT_24_BIT},
            AlsaPcmFormatMap{SNDRV_PCM_FORMAT_S32_LE, PcmType::INT_32_BIT},
            AlsaPcmFormatMap{SNDRV_PCM_FORMAT_FLOAT_LE, PcmType::FLOAT_32_BIT},
    });

    const bool validCardAndDevice = validCard >= 0 && validDevice >= 0;
    CHECK(validCardAndDevice)
            << __func__ << ": invalid card=" << validCard << " device=" << validDevice;
    if (!validCardAndDevice) {
        LOG(WARNING) << __func__ << ": invalid card=" << validCard
                     << " device=" << validDevice;
        return {};
    }

    std::array<char, kAlsaNodePathMaxLength> node;
    const bool validPcmNodePath = makeAlsaPcmDeviceNodePath(
            node, validCard, validDevice,
            isOutputDirection ? kAlsaPlaybackNodeSuffix : kAlsaCaptureNodeSuffix);
    CHECK(validPcmNodePath)
            << __func__ << ": snprintf failed for card=" << validCard << " device=" << validDevice;
    if (!validPcmNodePath) {
        LOG(WARNING) << __func__ << ": failed to build PCM node path for card=" << validCard
                     << " device=" << validDevice;
        return {};
    }

    const AlsaDeviceScopedFd fd(open(node.data(), O_RDWR | O_NONBLOCK | O_CLOEXEC));
    if (!fd.isValid()) {
        const int savedErrno = errno;
        LOG(WARNING) << __func__ << ": failed to open " << node.data() << ": "
                     << strerror(savedErrno);
        return {};
    }

    snd_pcm_hw_params baseParams;
    initHwParams(baseParams);
    if (!refine(fd.get(), baseParams)) {
        const int savedErrno = errno;
        LOG(WARNING) << __func__ << ": HW_REFINE failed for " << node.data() << ": "
                     << strerror(savedErrno);
        return {};
    }

    const snd_mask& formatMask = paramMask(baseParams, SNDRV_PCM_HW_PARAM_FORMAT);
    const snd_interval& channelInterval = paramInterval(baseParams, SNDRV_PCM_HW_PARAM_CHANNELS);
    const snd_interval& rateInterval = paramInterval(baseParams, SNDRV_PCM_HW_PARAM_RATE);

    if (intervalIsEmpty(channelInterval) || intervalIsEmpty(rateInterval)) {
        LOG(WARNING) << __func__ << ": empty channel or rate interval for " << node.data();
        return {};
    }

    // Query supported channel maps directly from ALSA Kernel CTL node.
    const auto chmaps = queryAlsaChannelMaps(validCard, validDevice, isOutputDirection);

    std::vector<ProfileAccumulator> profileAccumulators;
    const unsigned int channelMax = std::min(channelInterval.max, kMaxSupportedChannels);
    const std::vector<unsigned int> candidateSampleRates = makeCandidateSampleRates(rateInterval);

    LOG(VERBOSE) << __func__ << ": " << node.data() << " base constraints: channels=["
                 << channelInterval.min << ".." << channelInterval.max << "] rates=["
                 << rateInterval.min << ".." << rateInterval.max
                 << "] candidateRates=" << candidateSampleRates.size();

    for (const auto& format : kSupportedPcmFormats) {
        if (!maskHasBit(formatMask, format.alsaFormat)) {
            continue;
        }

        LOG(VERBOSE) << __func__ << ": probing ALSA format=" << format.alsaFormat;

        for (unsigned int channels = channelInterval.min; channels <= channelMax; ++channels) {
            if (!intervalContains(channelInterval, channels)) {
                continue;
            }

            std::vector<AudioChannelLayout> layouts;
            if (auto it = chmaps.find(channels); it != chmaps.end()) {
                layouts = it->second;
            }

            // Fallback: If channel map wasn't advertised but channels exceed kMaxSupportedChannels,
            // skip.
            if (layouts.empty() && indexMaskFromChannelCount(channels) == 0) {
                continue;
            }

            for (const unsigned int sampleRate : candidateSampleRates) {
                if (!isProfileSupported(fd.get(), format.alsaFormat, channels, sampleRate)) {
                    continue;
                }

                LOG(VERBOSE) << __func__ << ": accepted format=" << format.alsaFormat
                             << " channels=" << channels << " rate=" << sampleRate;

                auto& profile =
                        getOrCreateProfile(profileAccumulators, format.pcmType, channels, layouts);
                if (sampleRate <= static_cast<unsigned int>(std::numeric_limits<int32_t>::max())) {
                    appendUnique(profile.sampleRates, static_cast<int32_t>(sampleRate));
                }
            }
        }
    }

    std::vector<AudioProfile> profiles;
    profiles.reserve(profileAccumulators.size());
    for (auto& accumulator : profileAccumulators) {
        auto& profile = accumulator.profile;
        if (!profile.sampleRates.empty() && !profile.channelMasks.empty()) {
            std::ranges::sort(profile.sampleRates);
            profiles.push_back(std::move(profile));
        }
    }

    profiles = mergeProfilesWithSameSampleRates(std::move(profiles));
    for (auto& profile : profiles) {
        appendIndexMasksForLayoutMasks(profile.channelMasks);
    }

    LOG(VERBOSE) << __func__ << ": " << ::android::internal::ToString(profiles);
    return profiles;
}

}  // namespace qti::audio::core::alsa::internal
