/*
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#pragma once

#include <aidl/android/media/audio/common/AudioProfile.h>

#include <vector>

namespace qti::audio::core::alsa::internal {

/**
 * Checks whether an ALSA PCM device node exists for the given card, device, and direction.
 *
 * This is a lightweight availability check. It does not open the device or
 * validate hardware constraints. The queried device node is direction-specific:
 *
 *   - output/playback: /dev/snd/pcmC<card>D<device>p
 *   - input/capture:  /dev/snd/pcmC<card>D<device>c
 *
 * @param card ALSA card number. Must be non-negative.
 * @param device ALSA PCM device number. Must be non-negative.
 * @param isOutputDirection true for playback, false for capture.
 * @param retryOnHotplugRace true to briefly retry when userspace may observe a
 *        hotplug event before the ALSA PCM node is fully registered by the driver.
 *        Defaults to false.
 * @return true if the direction-specific PCM node exists, false otherwise.
 */
bool isAlsaCardAvailable(const int card, const int device, const bool isOutputDirection,
                         const bool retryOnHotplugRace = false);

/**
 * Queries PCM profiles supported by a Linux ALSA hardware PCM device.
 *
 * This API talks directly to the ALSA kernel UAPI. It does not use libasound.
 * The queried device node is derived from the card, device, and direction:
 *
 *   - output/playback: /dev/snd/pcmC<validCard>D<validDevice>p
 *   - input/capture:  /dev/snd/pcmC<validCard>D<validDevice>c
 *
 * Internally, the implementation uses SNDRV_PCM_IOCTL_HW_REFINE on the PCM
 * device node. It first obtains broad hardware constraints, then validates
 * each candidate tuple of PCM format, channel count, and sample rate with a
 * second HW_REFINE call that pins those exact values. This avoids treating an
 * ALSA min/max interval as if every value in the interval is supported, which
 * is especially important for detachable devices such as USB audio.
 *
 * Returned AudioProfile contents:
 *
 *   - AudioProfile::format is populated as PCM AudioFormatDescription.
 *   - AudioProfile::format.pcm is mapped from supported ALSA PCM formats:
 *       - SNDRV_PCM_FORMAT_U8       -> PcmType::UINT_8_BIT
 *       - SNDRV_PCM_FORMAT_S16_LE   -> PcmType::INT_16_BIT
 *       - SNDRV_PCM_FORMAT_S24_LE   -> PcmType::INT_24_BIT
 *       - SNDRV_PCM_FORMAT_S24_3LE  -> PcmType::INT_24_BIT
 *       - SNDRV_PCM_FORMAT_S32_LE   -> PcmType::INT_32_BIT
 *       - SNDRV_PCM_FORMAT_FLOAT_LE -> PcmType::FLOAT_32_BIT
 *   - AudioProfile::sampleRates contains exact sample rates verified against
 *     the ALSA hardware constraints.
 *   - AudioProfile::channelMasks contains ALSA channel-map-derived AIDL
 *     layout masks when the driver advertises channel maps for the requested
 *     direction. If no valid channel map is advertised for a channel count, it
 *     falls back to an AIDL index mask derived from that verified channel count.
 *   - AudioProfile::name is left empty.
 *   - AudioProfile::encapsulationType remains the AIDL default.
 *
 * The returned vector may contain more than one profile for the same PCM type
 * when different channel counts support different sample-rate sets. Keeping
 * those combinations separate prevents over-claiming unsupported tuples.
 *
 * Limitations:
 *
 *   - Only linear little-endian PCM formats listed above are mapped into AIDL
 *     PCM profiles.
 *   - Encoded/non-PCM bitstream formats are not reported.
 *   - ALSA channel-map controls are used only when all positions in a reported
 *     map have AIDL layout-mask equivalents. Unmapped positions fall back to
 *     channel-count-derived index masks.
 *   - Candidate sample-rate discovery is based on common PCM rates plus the
 *     ALSA-reported min and max rates. A device supporting only unusual
 *     discrete rates that are neither common nor min/max may require extending
 *     the implementation's candidate-rate table.
 *
 * @param validCard ALSA card number. Must be non-negative.
 * @param validDevice ALSA PCM device number. Must be non-negative.
 * @param isOutputDirection true for playback, false for capture.
 * @return Verified hardware-supported PCM profiles. Returns an empty vector if
 *         card/device values are invalid, the PCM node cannot be opened, the
 *         kernel query fails, or no supported PCM profile is found.
 */
std::vector<::aidl::android::media::audio::common::AudioProfile> getHardwareSupportedProfiles(
        const int validCard, const int validDevice, const bool isOutputDirection);

}  // namespace qti::audio::core::alsa::internal
