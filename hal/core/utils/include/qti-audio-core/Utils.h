/*
 * Copyright (C) 2022 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/*
 * Changes from Qualcomm Technologies, Inc. are provided under the following license:
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#pragma once

#include <aidl/android/hardware/audio/core/VendorParameter.h>
#include <aidl/android/hardware/audio/common/SourceMetadata.h>
#include <aidl/android/hardware/audio/common/SinkMetadata.h>
#include <aidl/android/hardware/audio/effect/Descriptor.h>
#include <aidl/android/media/audio/common/AudioDevice.h>
#include <aidl/android/media/audio/common/AudioInputFlags.h>
#include <aidl/android/media/audio/common/AudioMode.h>
#include <aidl/android/media/audio/common/AudioOutputFlags.h>
#include <aidl/android/media/audio/common/AudioPortConfig.h>
#include <aidl/android/media/audio/common/AudioProfile.h>
#include <aidl/android/media/audio/common/AudioUuid.h>
#include <aidl/qti/audio/core/VString.h>
#include <system/audio.h>

#include <algorithm>
#include <map>
#include <numeric>
#include <optional>
#include <set>
#include <vector>

namespace ndk {

// This enables use of 'error/expected_utils' for ScopedAStatus.

inline bool errorIsOk(const ScopedAStatus& s) {
    return s.isOk();
}

inline std::string errorToString(const ScopedAStatus& s) {
    return s.getDescription();
}

}  // namespace ndk

namespace qti::audio::core {

// classes using this macros must provide getPrefixLog
#define STREAM_LOG(severity) LOG(severity) << getPrefixLog() << ": " << __func__ << ": "

#define HAL_LOGV STREAM_LOG(VERBOSE)
#define HAL_LOGD STREAM_LOG(DEBUG)
#define HAL_LOGI STREAM_LOG(INFO)
#define HAL_LOGW STREAM_LOG(WARNING)
#define HAL_LOGE STREAM_LOG(ERROR)
#define HAL_LOGF STREAM_LOG(FATAL)
/*
* Helper class used by streams when the target audio format differs
* from input audio format. This can happen if underlying layers don't support certain formats.
* In that case, convert the unsupported format to supported format
* using a aux buffer.
*/
class BufferFormatConverter {
  public:
    BufferFormatConverter(audio_format_t inFormat, audio_format_t outFormat, size_t bufSize);
    ~BufferFormatConverter() = default;

    /*
    * @brief converts the input buffer from input format to output format.
    * @param buffer, buffer to be converted.
    * @param bytes total number of bytes in the buffer.
    * @returns pointer to converted buffer and size of converted buffer in case of success.
    * nullopt in case when bytes exceed the allocated size during setup.
    */
    std::optional<std::pair<uint8_t*, size_t>> convert(const void* buffer, size_t bytes);
    size_t getInputBytesPerSample() { return mInBytesPerSample; }
    size_t getOutputBytesPerSample() { return mOutBytesPerSample; }

  private:
    audio_format_t mInFormat = AUDIO_FORMAT_PCM_16_BIT;
    audio_format_t mOutFormat = AUDIO_FORMAT_PCM_16_BIT;
    std::unique_ptr<uint8_t[]> mBuffer{nullptr};
    size_t mAllocSize;
    size_t mOutBytesPerSample;
    size_t mInBytesPerSample;

    // Disallow copy and move assignments / constructors.
    BufferFormatConverter(const BufferFormatConverter&) = delete;
    BufferFormatConverter& operator=(const BufferFormatConverter&) = delete;
    BufferFormatConverter& operator=(BufferFormatConverter&& other) = delete;
    BufferFormatConverter(BufferFormatConverter&& other) = delete;
};

bool isMixPortConfig(const ::aidl::android::media::audio::common::AudioPortConfig&) noexcept;

bool isInputMixPortConfig(const ::aidl::android::media::audio::common::AudioPortConfig&) noexcept;

bool isDevicePortConfig(const ::aidl::android::media::audio::common::AudioPortConfig&) noexcept;

bool isOutputAudioDevice(const ::aidl::android::media::audio::common::AudioDevice&) noexcept;

bool isTelephonyRXDevice(const ::aidl::android::media::audio::common::AudioDevice&) noexcept;

bool isTelephonyTXDevice(const ::aidl::android::media::audio::common::AudioDevice&) noexcept;

bool isBluetoothSCODevice(const ::aidl::android::media::audio::common::AudioDevice&) noexcept;

bool isBluetoothLEDevice(const ::aidl::android::media::audio::common::AudioDevice&) noexcept;

bool isBluetoothLETXDevice(const ::aidl::android::media::audio::common::AudioDevice&) noexcept;

bool isBluetoothDevice(const ::aidl::android::media::audio::common::AudioDevice&) noexcept;

bool hasBluetoothDevice(const std::vector<::aidl::android::media::audio::common::AudioDevice>&) noexcept;

bool isBluetoothA2dpDevice(const ::aidl::android::media::audio::common::AudioDevice&) noexcept;

bool isBluetoothA2dpTXDevice(const ::aidl::android::media::audio::common::AudioDevice&) noexcept;

bool hasBluetoothLEDevice(const std::vector<::aidl::android::media::audio::common::AudioDevice>&) noexcept;

bool hasBluetoothA2dpDevice(const std::vector<::aidl::android::media::audio::common::AudioDevice>&) noexcept;

bool isBluetoothLEBroadcastDevice(const ::aidl::android::media::audio::common::AudioDevice&) noexcept;

bool hasInputMMapFlag(const ::aidl::android::media::audio::common::AudioIoFlags&) noexcept;

bool hasOutputMMapFlag(const ::aidl::android::media::audio::common::AudioIoFlags&) noexcept;

bool hasMMapFlagsEnabled(const ::aidl::android::media::audio::common::AudioIoFlags&) noexcept;

bool isInputAFEProxyDevice(const ::aidl::android::media::audio::common::AudioDevice&) noexcept;

bool isIPDevice(const ::aidl::android::media::audio::common::AudioDevice&) noexcept;
bool isIPInDevice(const ::aidl::android::media::audio::common::AudioDevice&) noexcept;
bool isIPOutDevice(const ::aidl::android::media::audio::common::AudioDevice&) noexcept;

bool isOutputSpeakerEarpiece(const ::aidl::android::media::audio::common::AudioDevice&) noexcept;
bool hasOutputSpeakerEarpiece(
        const std::vector<::aidl::android::media::audio::common::AudioDevice>&) noexcept;

bool isHdmiDevice(const ::aidl::android::media::audio::common::AudioDevice&) noexcept;
bool isUsbDevice(const ::aidl::android::media::audio::common::AudioDevice&) noexcept;
bool isValidAlsaAddr(const std::vector<int>& alsaAddress) noexcept;
bool isInputDevice(const ::aidl::android::media::audio::common::AudioDevice&) noexcept;
bool isOutputDevice(const ::aidl::android::media::audio::common::AudioDevice&) noexcept;

bool hasOutputDirectFlag(const ::aidl::android::media::audio::common::AudioIoFlags&) noexcept;

bool hasOutputRawFlag(const ::aidl::android::media::audio::common::AudioIoFlags&) noexcept;
bool hasInputRawFlag(const ::aidl::android::media::audio::common::AudioIoFlags&) noexcept;

bool hasOutputVoipRxFlag(const ::aidl::android::media::audio::common::AudioIoFlags&) noexcept;
bool hasOutputDeepBufferFlag(const ::aidl::android::media::audio::common::AudioIoFlags&) noexcept;

bool hasOutputCompressOffloadFlag(
        const ::aidl::android::media::audio::common::AudioIoFlags&) noexcept;

bool hasOutputCompressOffloadFlag(
        const ::aidl::android::media::audio::common::AudioPortConfig&) noexcept;

bool hasInputHotwordFlag(const ::aidl::android::media::audio::common::AudioIoFlags&) noexcept;

std::optional<aidl::android::media::audio::common::AudioSource> getAudioSource(
        const ::aidl::android::media::audio::common::AudioPortConfig&) noexcept;

std::optional<int32_t> getSampleRate(
        const ::aidl::android::media::audio::common::AudioPortConfig&) noexcept;

std::vector<int32_t> getActiveInputMixPortConfigIds(
        const std::vector<::aidl::android::media::audio::common::AudioPortConfig>&
                activePortConfigs);

template <class T>
std::ostream& operator<<(std::ostream& os, const std::vector<T>& list) noexcept {
    os << std::accumulate(list.cbegin(), list.cend(), std::string(""),
                          [](auto&& prev, const auto& l) {
                              return std::move(prev.append(",").append(l.toString()));
                          });
    return os;
}

template <class T>
bool operator==(const std::vector<T>& left, const std::vector<T>& right) noexcept {
    if (left.size() != right.size()) {
        return false;
    }
    return std::equal(left.cbegin(), left.cend(), right.cbegin());
}

int64_t getInt64FromString(const std::string& s) noexcept;

float getFloatFromString(const std::string& s) noexcept;

bool getBoolFromString(const std::string& s) noexcept;

bool setParameter(const ::aidl::qti::audio::core::VString& parcel,
                  ::aidl::android::hardware::audio::core::VendorParameter& parameter) noexcept;

template <typename W>
bool extractParameter(const ::aidl::android::hardware::audio::core::VendorParameter& p,
                      decltype(W::value)* v) {
    std::optional<W> value;
    int32_t result = p.ext.getParcelable(&value);
    if (result == 0 && value.has_value()) {
        *v = value.value().value;
        return true;
    }
    return false;
}

// Return whether all the elements in the vector are unique.
template <typename T>
bool all_unique(const std::vector<T>& v) {
    return std::set<T>(v.begin(), v.end()).size() == v.size();
}

// Erase all the specified elements from a map.
template <typename C, typename V>
auto erase_all(C& c, const V& keys) {
    auto oldSize = c.size();
    for (auto& k : keys) {
        c.erase(k);
    }
    return oldSize - c.size();
}

// Erase all the elements in the container that satisfy the provided predicate.
template <typename C, typename P>
auto erase_if(C& c, P pred) {
    auto oldSize = c.size();
    for (auto it = c.begin(); it != c.end();) {
        if (pred(*it)) {
            it = c.erase(it);
        } else {
            ++it;
        }
    }
    return oldSize - c.size();
}

// Erase all the elements in the map that have specified values.
template <typename C, typename V>
auto erase_all_values(C& c, const V& values) {
    return erase_if(c, [values](const auto& pair) { return values.count(pair.second) != 0; });
}

// Return non-zero count of elements for any of the provided keys.
template <typename M, typename V>
size_t count_any(const M& m, const V& keys) {
    for (auto& k : keys) {
        if (size_t c = m.count(k); c != 0) return c;
    }
    return 0;
}

// Assuming that M is a map whose values have an 'id' field,
// find an element with the specified id.
template <typename M>
auto findById(M& m, int32_t id) {
    return std::find_if(m.begin(), m.end(), [&](const auto& p) { return p.second.id == id; });
}

// Assuming that the vector contains elements with an 'id' field,
// find an element with the specified id.
template <typename T>
auto findById(std::vector<T>& v, int32_t id) {
    return std::find_if(v.begin(), v.end(), [&](const auto& e) { return e.id == id; });
}

template <typename T>
auto findById(const std::vector<T>& v, int32_t id) {
    return std::find_if(v.begin(), v.end(), [&](const auto& e) { return e.id == id; });
}

// Return elements from the vector that have specified ids, also
// optionally return which ids were not found.
template <typename T>
std::vector<T*> selectByIds(std::vector<T>& v, const std::vector<int32_t>& ids,
                            std::vector<int32_t>* missingIds = nullptr) {
    std::vector<T*> result;
    std::set<int32_t> idsSet(ids.begin(), ids.end());
    for (size_t i = 0; i < v.size(); ++i) {
        T& e = v[i];
        if (idsSet.count(e.id) != 0) {
            result.push_back(&v[i]);
            idsSet.erase(e.id);
        }
    }
    if (missingIds) {
        *missingIds = std::vector(idsSet.begin(), idsSet.end());
    }
    return result;
}

// Assuming that M is a map whose keys' type is K and values' type is V,
// return the corresponding value of the given key from the map or default
// value if the key is not found.
template <typename M, typename K, typename V>
auto findValueOrDefault(const M& m, const K& key, V defaultValue) {
    auto it = m.find(key);
    return it == m.end() ? defaultValue : it->second;
}

// Assuming that M is a map whose keys' type is K, return the given key if it
// is found from the map or default value.
template <typename M, typename K>
auto findKeyOrDefault(const M& m, const K& key, K defaultValue) {
    auto it = m.find(key);
    return it == m.end() ? defaultValue : key;
}

/*
* create a VendorParameter from a id and value, primarly used with getVendorParameters.
*/
::aidl::android::hardware::audio::core::VendorParameter makeVendorParameter(const std::string& id,
                                                                            const std::string& value);

/*
* convert bool value to the corresponding string value
* true -> "true"
* false -> "false"
*/
std::string makeParamValue(bool const&) noexcept;

constexpr size_t getPcmSampleSizeInBytes(::aidl::android::media::audio::common::PcmType pcm) {
    using ::aidl::android::media::audio::common::PcmType;
    switch (pcm) {
        case PcmType::UINT_8_BIT:
            return 1;
        case PcmType::INT_16_BIT:
            return 2;
        case PcmType::INT_32_BIT:
            return 4;
        case PcmType::FIXED_Q_8_24:
            return 4;
        case PcmType::FLOAT_32_BIT:
            return 4;
        case PcmType::INT_24_BIT:
            return 3;
    }
    return 0;
}

size_t getChannelCount(
        const ::aidl::android::media::audio::common::AudioChannelLayout& layout,
        int32_t mask = std::numeric_limits<int32_t>::max()) noexcept;

/*
 * Finds an audio profile that can support one complete audio configuration.
 *
 * A profile list may contain multiple profiles with the same audio format, but
 * with different supported channel masks or sample rates. Therefore, validating
 * only by format is not sufficient. This helper returns a profile only when the
 * requested format and all specified optional constraints are supported by the
 * same profile.
 *
 * Example with duplicate format:
 *   Profile A: format = PCM_16_BIT, channelMasks = [STEREO], sampleRates = [48000]
 *   Profile B: format = PCM_16_BIT, channelMasks = [MONO],   sampleRates = [16000]
 *
 *   A request for PCM_16_BIT + MONO + 16000 must match Profile B. It must not
 *   fail only because Profile A is the first PCM_16_BIT profile, and it must not
 *   pass by combining MONO from one profile with 16000 from another profile.
 *
 * Example with the same format and duplicate sample rate:
 *   Profile A: format = PCM_16_BIT, channelMasks = [STEREO], sampleRates = [48000]
 *   Profile B: format = PCM_16_BIT, channelMasks = [MONO],   sampleRates = [48000]
 *
 *   A request for PCM_16_BIT + MONO + 48000 must match Profile B even though
 *   48000 also appears in Profile A.
 *
 * Example with the same format and duplicate channel mask:
 *   Profile A: format = PCM_16_BIT, channelMasks = [STEREO], sampleRates = [48000]
 *   Profile B: format = PCM_16_BIT, channelMasks = [STEREO], sampleRates = [96000]
 *
 *   A request for PCM_16_BIT + STEREO + 96000 must match Profile B even though
 *   STEREO also appears in Profile A.
 *
 * Negative examples:
 *   Profile A: format = PCM_16_BIT, channelMasks = [STEREO], sampleRates = [48000]
 *   Profile B: format = PCM_16_BIT, channelMasks = [MONO],   sampleRates = [16000]
 *
 *   A request for PCM_16_BIT + MONO + 48000 must fail because no single profile
 *   supports both MONO and 48000 together. Similarly, a request for PCM_16_BIT +
 *   STEREO + 16000 must fail because no single profile supports both STEREO and
 *   16000 together.
 *
 * Optional constraints are ignored when they are not specified. For example,
 * passing std::nullopt for sampleRate means that any sample rate supported by
 * the matching format/channel-mask profile is acceptable.
 *
 * Neutral examples:
 *   Profile A: format = PCM_16_BIT, channelMasks = [STEREO], sampleRates = [48000]
 *   Profile B: format = PCM_16_BIT, channelMasks = [MONO],   sampleRates = [16000]
 *
 *   A request for PCM_16_BIT + MONO + std::nullopt must match Profile B because
 *   the sample rate is unconstrained. A request for PCM_16_BIT + std::nullopt +
 *   48000 must match Profile A because the channel mask is unconstrained. A
 *   request for PCM_16_BIT + std::nullopt + std::nullopt may match either
 *   profile because both optional constraints are unconstrained.
 *
 * @param profiles Audio profiles to search.
 * @param format Audio format that the matching profile must support.
 * @param channelMask Optional channel mask that the matching profile must support.
 * @param sampleRate Optional sample rate that the matching profile must support.
 * @return Pointer to the first profile that satisfies the format and all
 *         specified optional constraints, or nullptr if no such profile exists.
 */
const ::aidl::android::media::audio::common::AudioProfile* getSupportedAudioProfile(
        const std::vector<::aidl::android::media::audio::common::AudioProfile>& profiles,
        const ::aidl::android::media::audio::common::AudioFormatDescription& format,
        const std::optional<::aidl::android::media::audio::common::AudioChannelLayout>& channelMask,
        const std::optional<::aidl::android::media::audio::common::Int>& sampleRate) noexcept;

/*
 * Picks the channel mask from `candidates` that is "nearest" to `requested`,
 * measured by channel count (see getChannelCount()). On a tie, prefers the
 * candidate with the higher channel count.
 *
 * Example:
 *   candidates = [MONO (1ch), STEREO (2ch), 5.1 (6ch)], requested = QUAD (4ch)
 *   -> distances are 3, 2, 2. STEREO and 5.1 tie at distance 2, so the higher
 *      channel count wins -> returns 5.1.
 *
 * Example (no tie):
 *   candidates = [MONO (1ch), STEREO (2ch)], requested = 5.1 (6ch)
 *   -> returns STEREO (distance 4 vs MONO's distance 5).
 *
 * @param candidates Channel masks to choose from; must be non-empty.
 * @param requested The channel mask that could not be matched exactly.
 * @return The nearest channel mask from `candidates`.
 */
::aidl::android::media::audio::common::AudioChannelLayout pickNearestChannelMask(
        const std::vector<::aidl::android::media::audio::common::AudioChannelLayout>& candidates,
        const ::aidl::android::media::audio::common::AudioChannelLayout& requested) noexcept;

/*
 * Picks the sample rate from `candidates` that is numerically nearest to
 * `requested`. On a tie, prefers the higher rate.
 *
 * Example:
 *   candidates = [44100, 48000, 96000], requested = 45000
 *   -> returns 44100 (distance 900 vs 48000's distance 3000).
 *
 * Example (tie):
 *   candidates = [44100, 48000], requested = 46050
 *   -> both are 1950 away -> returns 48000 (the higher one).
 *
 * @param candidates Sample rates to choose from; must be non-empty.
 * @param requested The sample rate that could not be matched exactly.
 * @return The nearest sample rate from `candidates`.
 */
int32_t pickNearestSampleRate(const std::vector<int32_t>& candidates, int32_t requested) noexcept;

/*
 * Finds the audio profile "nearest" to a requested (format, channelMask,
 * sampleRate) triplet when no single profile satisfies it exactly (see
 * getSupportedAudioProfile()). Decides format, then channelMask, then
 * sampleRate, in that priority order: a field is kept as requested whenever
 * some remaining candidate profile still supports it; otherwise it is
 * substituted with the nearest supported value (pickNearestChannelMask() /
 * pickNearestSampleRate()) and the candidate set is narrowed to profiles
 * that offer that value. The profile that survives all three steps supplies
 * every substituted field, so the result is always a real, jointly-valid
 * profile - never a combination synthesized across multiple profiles.
 *
 * Only PCM requests are refined. If `requestedFormat` is not a PCM format
 * (e.g. AC3, DTS, other bitstream/compressed formats), this returns nullptr
 * immediately - sample rate and channel mask are just descriptive of a fixed
 * encoded stream for those formats, so there is nothing to compare or adjust,
 * and swapping to a different profile could misrepresent the passthrough.
 * Symmetrically, when the requested PCM format itself has no matching
 * profile, the format-substitution fallback only considers other PCM
 * profiles - it will never suggest a compressed profile as a stand-in for a
 * PCM request.
 *
 * Example - only sample rate needs to move:
 *   Profile A: format = PCM_16_BIT, channelMasks = [STEREO], sampleRates = [48000]
 *   Requested: PCM_16_BIT + STEREO + 44100
 *   -> format and channelMask already match Profile A, so only sampleRate is
 *      substituted: decided = PCM_16_BIT + STEREO + 48000 (nearest to 44100).
 *
 * Example - format has no match at all, channelMask/sampleRate follow it:
 *   Profile A: format = PCM_16_BIT, channelMasks = [STEREO], sampleRates = [48000]
 *   Profile B: format = PCM_24_BIT, channelMasks = [5.1],    sampleRates = [96000]
 *   Requested: PCM_32_BIT + STEREO + 48000  (no profile has PCM_32_BIT)
 *   -> format can't be kept, so candidates = [A, B] (both PCM); STEREO narrows
 *      candidates to [A]; 48000 matches A exactly
 *      -> decided = PCM_16_BIT + STEREO + 48000.
 *
 * Example - format substitution cascades into channelMask/sampleRate too:
 *   Profile A: format = PCM_16_BIT, channelMasks = [STEREO], sampleRates = [48000]
 *   Profile B: format = PCM_24_BIT, channelMasks = [5.1],    sampleRates = [96000]
 *   Requested: PCM_32_BIT + 5.1 + 96000  (no profile has PCM_32_BIT)
 *   -> candidates = [A, B]; 5.1 narrows to [B]; 96000 matches B exactly
 *      -> decided = PCM_24_BIT + 5.1 + 96000 (format, then channelMask, then
 *         sampleRate all resolved from the one profile that fits best).
 *
 * Example - compressed request, no refinement attempted:
 *   Profile A: format = PCM_16_BIT, channelMasks = [STEREO], sampleRates = [48000]
 *   Profile B: format = AC3,        channelMasks = [5.1],    sampleRates = [48000]
 *   Requested: DTS + 5.1 + 48000  (no profile has DTS)
 *   -> requestedFormat.type != PCM -> returns nullptr right away, even though
 *      Profile B's channelMask/sampleRate would otherwise "match".
 *
 * Example - PCM request never falls back to a compressed profile:
 *   Profile A: format = AC3, channelMasks = [5.1], sampleRates = [48000]
 *   Requested: PCM_16_BIT + 5.1 + 48000  (port has no PCM profile at all)
 *   -> requestedFormat is PCM, but the "no PCM profile has this format"
 *      fallback set is restricted to PCM profiles, which is empty here
 *      -> returns nullptr; never suggests switching to AC3 Profile A.
 *
 * @param profiles Audio profiles to search; must be non-empty.
 * @param requestedFormat Requested format; must be PCM for any refinement to
 *        be attempted at all (see above). Used to decide the format first,
 *        falling back to other PCM profiles if none has this exact format.
 * @param requestedChannelMask Optional requested channel mask; left unset in
 *        the output if unset here (never invented).
 * @param requestedSampleRate Optional requested sample rate; left unset in
 *        the output if unset here (never invented).
 * @param decidedChannelMask Out: the channel mask to suggest (kept or
 *        substituted), or unset if `requestedChannelMask` was unset.
 * @param decidedSampleRate Out: the sample rate to suggest (kept or
 *        substituted), or unset if `requestedSampleRate` was unset.
 * @return The chosen profile (its `format` is the decided format), or
 *         nullptr if `profiles` is empty, or if `requestedFormat` is not PCM.
 */
const ::aidl::android::media::audio::common::AudioProfile* findNearestSupportedProfile(
        const std::vector<::aidl::android::media::audio::common::AudioProfile>& profiles,
        const ::aidl::android::media::audio::common::AudioFormatDescription& requestedFormat,
        const std::optional<::aidl::android::media::audio::common::AudioChannelLayout>&
                requestedChannelMask,
        const std::optional<::aidl::android::media::audio::common::Int>& requestedSampleRate,
        std::optional<::aidl::android::media::audio::common::AudioChannelLayout>* decidedChannelMask,
        std::optional<::aidl::android::media::audio::common::Int>* decidedSampleRate) noexcept;

constexpr size_t getFrameSizeInBytes(
        const ::aidl::android::media::audio::common::AudioFormatDescription& format,
        const ::aidl::android::media::audio::common::AudioChannelLayout& layout) {
    if (format == ::aidl::android::media::audio::common::AudioFormatDescription{}) {
        // Unspecified format. Return default value of pcm_16bit.
        return getPcmSampleSizeInBytes(::aidl::android::media::audio::common::PcmType::INT_16_BIT);
    }
    using ::aidl::android::media::audio::common::AudioFormatType;
    if (format.type == AudioFormatType::PCM) {
        return getPcmSampleSizeInBytes(format.pcm) * getChannelCount(layout);
    } else if (format.type == AudioFormatType::NON_PCM) {
        // For non-PCM formats always use the underlying PCM size. The default value for
        // PCM is "UINT_8_BIT", thus non-encapsulated streams have the frame size of 1.
        return getPcmSampleSizeInBytes(format.pcm);
    }
    // Something unexpected. Return default value of pcm_16bit.
    return getPcmSampleSizeInBytes(::aidl::android::media::audio::common::PcmType::INT_16_BIT);
}

constexpr bool isDefaultAudioFormat(
        const ::aidl::android::media::audio::common::AudioFormatDescription& desc) {
    return desc.type == ::aidl::android::media::audio::common::AudioFormatType::DEFAULT &&
           desc.pcm == ::aidl::android::media::audio::common::PcmType::DEFAULT &&
           desc.encoding.empty();
}

// The helper functions defined below are only applicable to the case when an enum type
// specifies zero-based bit positions, not bit masks themselves. This is why instantiation
// is restricted to certain enum types.
template <typename E>
using is_bit_position_enum = std::integral_constant<
        bool, std::is_same_v<E, ::aidl::android::media::audio::common::AudioInputFlags> ||
                      std::is_same_v<E, ::aidl::android::media::audio::common::AudioOutputFlags>>;

template <typename E, typename U = std::underlying_type_t<E>,
          typename = std::enable_if_t<is_bit_position_enum<E>::value>>
constexpr U makeBitPositionFlagMask(E flag) {
    return 1 << static_cast<U>(flag);
}

template <typename E, typename U = std::underlying_type_t<E>,
          typename = std::enable_if_t<is_bit_position_enum<E>::value>>
constexpr bool isBitPositionFlagSet(U mask, E flag) {
    return (mask & makeBitPositionFlagMask(flag)) != 0;
}

template <typename E, typename U = std::underlying_type_t<E>,
          typename = std::enable_if_t<is_bit_position_enum<E>::value>>
constexpr U makeBitPositionFlagMask(std::initializer_list<E> flags) {
    U result = 0;
    for (const auto flag : flags) {
        result |= makeBitPositionFlagMask(flag);
    }
    return result;
}

template <typename E, typename U = std::underlying_type_t<E>,
          typename = std::enable_if_t<is_bit_position_enum<E>::value>>
constexpr bool areAllBitPositionFlagsSet(U mask, std::initializer_list<E> flags) {
    return (mask & makeBitPositionFlagMask<E>(flags)) == makeBitPositionFlagMask<E>(flags);
}

template <typename E, typename U = std::underlying_type_t<E>,
          typename = std::enable_if_t<is_bit_position_enum<E>::value>>
constexpr bool isAnyBitPositionFlagSet(U mask, std::initializer_list<E> flags) {
    return (mask & makeBitPositionFlagMask<E>(flags)) != 0;
}

constexpr int32_t frameCountFromDurationUs(long durationUs, int32_t sampleRateHz) {
    return (static_cast<long long>(durationUs) * sampleRateHz) / 1000000LL;
}

constexpr int32_t frameCountFromDurationMs(int32_t durationMs, int32_t sampleRateHz) {
    return frameCountFromDurationUs(durationMs * 1000, sampleRateHz);
}

constexpr bool hasMmapFlag(const ::aidl::android::media::audio::common::AudioIoFlags& flags) {
    return (flags.getTag() == ::aidl::android::media::audio::common::AudioIoFlags::Tag::input &&
            isBitPositionFlagSet(
                    flags.get<::aidl::android::media::audio::common::AudioIoFlags::Tag::input>(),
                    ::aidl::android::media::audio::common::AudioInputFlags::MMAP_NOIRQ)) ||
           (flags.getTag() == ::aidl::android::media::audio::common::AudioIoFlags::Tag::output &&
            isBitPositionFlagSet(
                    flags.get<::aidl::android::media::audio::common::AudioIoFlags::Tag::output>(),
                    ::aidl::android::media::audio::common::AudioOutputFlags::MMAP_NOIRQ));
}

// Some values are reserved for use by the system code only.
// HALs must not accept or emit values outside from the provided list.
constexpr std::array<::aidl::android::media::audio::common::AudioMode, 5> kValidAudioModes = {
        ::aidl::android::media::audio::common::AudioMode::NORMAL,
        ::aidl::android::media::audio::common::AudioMode::RINGTONE,
        ::aidl::android::media::audio::common::AudioMode::IN_CALL,
        ::aidl::android::media::audio::common::AudioMode::IN_COMMUNICATION,
        ::aidl::android::media::audio::common::AudioMode::CALL_SCREEN,
};

constexpr bool isValidAudioMode(::aidl::android::media::audio::common::AudioMode mode) {
    return std::find(kValidAudioModes.begin(), kValidAudioModes.end(), mode) !=
           kValidAudioModes.end();
}

::aidl::android::media::audio::common::AudioUuid stringToUuid(const char* str);

bool isValidPlaybackTrackMetadataTag(const std::string& tag) noexcept;
bool isValidRecordTrackMetadataTag(const std::string& tag) noexcept;
bool isValidPlaybackTrackMetadata(
        const aidl::android::hardware::audio::common::PlaybackTrackMetadata&
                playbackTrackMetadata) noexcept;
bool isValidRecordTrackMetadata(const aidl::android::hardware::audio::common::RecordTrackMetadata&
                                        recordTrackMetadata) noexcept;
bool isValidSourceMetadata(
        const aidl::android::hardware::audio::common::SourceMetadata& sourceMetadata) noexcept;
bool isValidSinkMetadata(
        const aidl::android::hardware::audio::common::SinkMetadata& sinkMetadata) noexcept;

bool isNoneDevice(const ::aidl::android::media::audio::common::AudioDevice&) noexcept;
bool hasNoneDevice(const std::vector<::aidl::android::media::audio::common::AudioDevice>&) noexcept;

} // namespace qti::audio::core
