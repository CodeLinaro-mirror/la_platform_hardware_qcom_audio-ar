/*
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#include <cmath>

#define LOG_TAG "AHAL_StreamOut_QTI"

#include <android-base/logging.h>
#include <audio_utils/clock.h>
#include <hardware/audio.h>
#include <qti-audio-core/Module.h>
#include <qti-audio-core/ModulePrimary.h>
#include <qti-audio-core/StreamOutPrimary.h>
#include <qti-audio/PlatformConverter.h>
#include <qti-audio-core/Parameters.h>
#include <cutils/properties.h>

using aidl::android::hardware::audio::common::AudioOffloadMetadata;
using aidl::android::hardware::audio::common::SinkMetadata;
using aidl::android::hardware::audio::common::SourceMetadata;
using aidl::android::media::audio::common::AudioDevice;
using aidl::android::media::audio::common::AudioDeviceAddress;
using aidl::android::media::audio::common::AudioDualMonoMode;
using aidl::android::media::audio::common::AudioLatencyMode;
using aidl::android::media::audio::common::AudioOffloadInfo;
using aidl::android::media::audio::common::AudioPlaybackRate;
using aidl::android::media::audio::common::MicrophoneDynamicInfo;
using aidl::android::media::audio::common::MicrophoneInfo;
using aidl::android::media::audio::common::AudioLatencyMode;
using aidl::android::media::audio::common::AudioChannelLayout;

using ::aidl::android::hardware::audio::core::IStreamCallback;
using ::aidl::android::hardware::audio::core::IStreamCommon;
using ::aidl::android::hardware::audio::core::StreamDescriptor;
using ::aidl::android::hardware::audio::core::VendorParameter;
using ::aidl::android::media::audio::common::AudioIoFlags;
using ::aidl::android::media::audio::common::AudioInputFlags;
using ::aidl::android::media::audio::common::AudioOutputFlags;
using aidl::android::media::audio::common::AudioPortExt;
using aidl::android::media::audio::common::AudioDevice;

// uncomment this to enable logging of very verbose logs like burst commands.
//#define VERY_VERBOSE_LOGGING 1

static bool karaoke = false;

namespace qti::audio::core {

std::mutex StreamOutPrimary::sourceMetadata_mutex_;
/* StreamOutPrimary supports two construction paths:

 1) An explicit, dependency-injected constructor where the caller provides
    the usecase tag, AudioExtension, and HalOffloadEffects. This enables
    better testability, policy-driven stream creation, and avoids reliance
    on singletons.

 2) A convenience constructor that auto-derives the usecase from the mix
    port config and audio devices, and relies on singleton instances.
    This preserves legacy behavior and simplifies existing call sites.
*/
// Explicit constructor: usecase and dependencies are provided by the caller.
StreamOutPrimary::StreamOutPrimary(
        StreamContext&& context,
        const SourceMetadata& sourceMetadata,
        const std::optional<AudioOffloadInfo>& offloadInfo,
        std::vector<AudioDevice> audioDevices,
        AudioExtension& audExt,
        const Usecase tag,
        HalOffloadEffects& halEffects)
    : StreamOut(std::move(context), offloadInfo),
      StreamCommonImpl(&(StreamOut::mContext), sourceMetadata),

      // ---- exactly matches class member order ----
      mAudioDevices(std::move(audioDevices)),
      mBytesWritten(0),
      mMuted(false),

      mTag(tag),
      mTagName(getName(mTag)),
      mFrameSizeBytes(getContext().getFrameSize()),

      mPlaybackRate(sDefaultPlaybackRate),

      mPlatform(Platform::getInstance()),
      mMixPortConfig(getContext().getMixPortConfig()),
      mHalEffects(halEffects),
      mAudExt(audExt)
{
    initParams();
}
// Convenience constructor: auto-detects usecase and uses singleton dependencies.
StreamOutPrimary::StreamOutPrimary(
        StreamContext&& context,
        const SourceMetadata& sourceMetadata,
        const std::optional<AudioOffloadInfo>& offloadInfo,
        std::vector<AudioDevice> audioDevices)
    : StreamOut(std::move(context), offloadInfo),
      StreamCommonImpl(&(StreamOut::mContext), sourceMetadata),

      // ---- exactly matches class member order ----
      mAudioDevices(std::move(audioDevices)),
      mBytesWritten(0),
      mMuted(false),

      mTag(getUsecaseTag(getContext().getMixPortConfig(), mAudioDevices)),
      mTagName(getName(mTag)),
      mFrameSizeBytes(getContext().getFrameSize()),

      mPlaybackRate(sDefaultPlaybackRate),

      mPlatform(Platform::getInstance()),
      mMixPortConfig(getContext().getMixPortConfig()),
      mHalEffects(HalOffloadEffects::getInstance()),
      mAudExt(AudioExtension::getInstance())
{
    initParams();
}

void StreamOutPrimary::initParams() {
    if (mTag == Usecase::PRIMARY_PLAYBACK) {
        mExt.emplace<PrimaryPlayback>();
    } else if (mTag == Usecase::DEEP_BUFFER_PLAYBACK) {
        mExt.emplace<DeepBufferPlayback>();
    } else if (mTag == Usecase::MEDIA_PLAYBACK) {
        mExt.emplace<MediaPlayback>();
    } else if (mTag == Usecase::MIRROR_PLAYBACK) {
        mExt.emplace<MirrorPlayback>();
    } else if (mTag == Usecase::SYS_NOTIFICATION_PLAYBACK) {
        mExt.emplace<SysNotificationPlayback>();
    } else if (mTag == Usecase::NAV_GUIDANCE_PLAYBACK) {
        mExt.emplace<NavGuidancePlayback>();
    } else if (mTag == Usecase::PHONE_PLAYBACK) {
        mExt.emplace<PhonePlayback>();
    } else if (mTag == Usecase::ALERTS_PLAYBACK) {
        mExt.emplace<AlertPlayback>();
    } else if (mTag == Usecase::FRONT_PASSANGER_PLAYBACK ) {
        mExt.emplace<FrontPassengerPlayback>();
    } else if (mTag == Usecase::REAR_SEAT_PLAYBACK ) {
        mExt.emplace<RearSeatPlayback>();
    } else if (mTag == Usecase::COMPRESS_OFFLOAD_PLAYBACK) {
        mExt.emplace<CompressPlayback>(mOffloadInfo.value(), this,
                                       mMixPortConfig);
    } else if (mTag == Usecase::PCM_OFFLOAD_PLAYBACK) {
        mExt.emplace<PcmOffloadPlayback>(mMixPortConfig);
    } else if (mTag == Usecase::VOIP_PLAYBACK) {
        mExt.emplace<VoipPlayback>();
    } else if (mTag == Usecase::SPATIAL_PLAYBACK) {
        mExt.emplace<SpatialPlayback>();
    } else if (mTag == Usecase::MMAP_PLAYBACK) {
        mExt.emplace<MMapPlayback>();
    } else if (mTag == Usecase::ULL_PLAYBACK) {
        mExt.emplace<UllPlayback>();
    } else if (mTag == Usecase::IN_CALL_MUSIC) {
        mExt.emplace<InCallMusic>();
    } else if (mTag == Usecase::HAPTICS_PLAYBACK) {
        mExt.emplace<HapticsPlayback>();
    } else if (mTag == Usecase::LOW_LATENCY_PLAYBACK) {
        mExt.emplace<LowLatencyPlayback>();
    }
    outFlags = mMixPortConfig.flags.value().get<AudioIoFlags::Tag::output>();
    if (mAudioDevices.size() == 1) {
        busAddr = mAudioDevices[0].address.get<AudioDeviceAddress::Tag::id>();
        LOG (VERBOSE) << __func__ << " AudioDeviceAddress: " << busAddr;
    }
    mHwVolumeSupported = isHwVolumeSupported();
    mHwPauseSupported = isHwPauseSupported();
    mHwFlushSupported = isHwFlushSupported();
    LOG(VERBOSE) << __func__ << " Hwpause: " << mHwPauseSupported << " HwFlush: " << mHwFlushSupported;
    mVolumes.assign(getChannelCount(mMixPortConfig.channelMask.value()), 1.0f);
    mPortVolumes.assign(mVolumes.size(), 1.0f);
    ioHandle_l = mMixPortConfig.ext.get<AudioPortExt::Tag::mix>().handle;
    std::ostringstream os;
    os << " : usecase: " << mTagName;
    os << " IoHandle: " << mMixPortConfig.ext.get<AudioPortExt::Tag::mix>().handle << " ";
    mLogPrefix = os.str();
    LOG(DEBUG) << __func__ << mLogPrefix;
}

bool StreamOutPrimary::isHwVolumeSupported() {
    switch (mTag) {
        case Usecase::COMPRESS_OFFLOAD_PLAYBACK:
        case Usecase::PCM_OFFLOAD_PLAYBACK:
        case Usecase::MMAP_PLAYBACK:
        case Usecase::VOIP_PLAYBACK:
        case Usecase::NAV_GUIDANCE_PLAYBACK:
        case Usecase::MEDIA_PLAYBACK:
        case Usecase::MIRROR_PLAYBACK:
        case Usecase::PRIMARY_PLAYBACK:
        case Usecase::DEEP_BUFFER_PLAYBACK:
        case Usecase::ALERTS_PLAYBACK:
        case Usecase::SYS_NOTIFICATION_PLAYBACK:
        case Usecase::PHONE_PLAYBACK:
        case Usecase::LOW_LATENCY_PLAYBACK:
        case Usecase::FRONT_PASSANGER_PLAYBACK:
        case Usecase::REAR_SEAT_PLAYBACK:
            return true;
        default:
            break;
    }
    return false;
}


bool StreamOutPrimary::isHwPauseSupported() {
    switch (mTag) {
        case Usecase::COMPRESS_OFFLOAD_PLAYBACK:
        case Usecase::PCM_OFFLOAD_PLAYBACK:
            return true;
        default:
            break;
    }
    return false;
}


bool StreamOutPrimary::isHwFlushSupported() {
    switch (mTag) {
        case Usecase::COMPRESS_OFFLOAD_PLAYBACK:
        case Usecase::PCM_OFFLOAD_PLAYBACK:
            return true;
        default:
            break;
    }
    return false;
}


struct BufferConfig StreamOutPrimary::getBufferConfig() {
    return mPlatform.getBufferConfig(mMixPortConfig, mTag);
}

StreamOutPrimary::~StreamOutPrimary() {
    shutdown_I();
    LOG(DEBUG) << __func__ << mLogPrefix;
}

// start of methods called from IModule
ndk::ScopedAStatus StreamOutPrimary::setConnectedDevices(
        const std::vector<::aidl::android::media::audio::common::AudioDevice>& devices) {
    mWorker->setIsConnected(!devices.empty());
    mConnectedDevices = devices;
    return configureConnectedDevices_I();
}

ndk::ScopedAStatus StreamOutPrimary::reconfigureConnectedDevices() {
    return configureConnectedDevices_I();
}

ndk::ScopedAStatus StreamOutPrimary::configureConnectedDevices_I() {
    if (mConnectedDevices.empty()) {
        LOG(DEBUG) << __func__ << mLogPrefix << ": stream is not connected";
        return ndk::ScopedAStatus::ok();
    }

    if (mTag == Usecase::LOW_LATENCY_PLAYBACK) {
        if (auto telephony = mContext.getTelephony().lock()) {
            telephony->onOutputPrimaryStreamDevices(mConnectedDevices);
        }
    }

    if (!mPalHandle) {
        LOG(WARNING) << __func__ << mLogPrefix << ": stream is not configured";
        return ndk::ScopedAStatus::ok();
    }

    auto connectedPalDevices =
            mPlatform.configureAndFetchPalDevices(mMixPortConfig, mTag, mConnectedDevices);

    if (int32_t ret = ::pal_stream_set_device(mPalHandle, connectedPalDevices.size(),
                                              connectedPalDevices.data());
        ret) {
        LOG(ERROR) << __func__ << mLogPrefix << " failed to set devices on stream, ret:" << ret;
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_STATE);
    }

    LOG(DEBUG) << __func__ << mLogPrefix << " connected to " << mConnectedDevices;

    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus StreamOutPrimary::configureMMapStream(int32_t* fd, int64_t* burstSizeFrames,
                                                         int32_t* flags,
                                                         int32_t* bufferSizeFrames) {
    if (mTag != Usecase::MMAP_PLAYBACK) {
        LOG(ERROR) << __func__ << mLogPrefix << " cannot call on non-MMAP stream types";
        return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
    }

    auto attr = mPlatform.getPalStreamAttributes(mMixPortConfig, false);
    if (!attr) {
        LOG(ERROR) << __func__ << mLogPrefix << " can't get pal attributes";
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_STATE);
    }
    attr->type = PAL_STREAM_ULTRA_LOW_LATENCY;
    std::string mmapBusAddr;
    for (const auto& device : mConnectedDevices) {
        if (device.address.getTag() == AudioDeviceAddress::Tag::id) {
            const std::string& addr = device.address.get<AudioDeviceAddress::Tag::id>();
            if (addr.find("BUS") != std::string::npos) {
                mmapBusAddr = addr;
                break;
            }
        }
    }

    attr->bus_addr = nullptr;
    if (!mmapBusAddr.empty()) {
        attr->bus_addr = strdup(mmapBusAddr.c_str());
        LOG(DEBUG) << __func__ << mLogPrefix << " bus_addr set successfully";
    } else {
        LOG(WARNING) << __func__ << mLogPrefix << " No bus address found, bus_addr will be NULL!";
    }
    auto palDevices = mPlatform.configureAndFetchPalDevices(mMixPortConfig, mTag, mConnectedDevices,
                                                            true /*dummyDevice*/);
    if (!palDevices.size()) {
        if (attr->bus_addr) {
            free(attr->bus_addr);
            attr->bus_addr = nullptr;
        }
        LOG(ERROR) << __func__ << mLogPrefix << " no connected devices on stream";
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_STATE);
    }
    uint64_t cookie = reinterpret_cast<uint64_t>(this);
    pal_stream_callback palFn = nullptr;
    attr->flags = static_cast<pal_stream_flags_t>(PAL_STREAM_FLAG_MMAP_NO_IRQ);
    if (int32_t ret = ::pal_stream_open(attr.get(), palDevices.size(), palDevices.data(), 0,
                                        nullptr, palFn, cookie, &(this->mPalHandle));
        ret) {
        if (attr->bus_addr) {
            free(attr->bus_addr);
            attr->bus_addr = nullptr;
        }
        LOG(ERROR) << __func__ << mLogPrefix << " pal stream open failed, ret:" << std::to_string(ret);
        mPalHandle = nullptr;
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_STATE);
    }

    auto bufConfig = getBufferConfig();
    const size_t ringBufSizeInBytes = bufConfig.bufferSize;
    const size_t ringBufCount = bufConfig.bufferCount;
    auto palBufferConfig = mPlatform.getPalBufferConfig(ringBufSizeInBytes, ringBufCount);
    LOG(DEBUG) << __func__ << mLogPrefix << " set pal_stream_set_buffer_size to "
               << std::to_string(ringBufSizeInBytes) << " with count "
               << std::to_string(ringBufCount);
    if (int32_t ret =
                ::pal_stream_set_buffer_size(this->mPalHandle, nullptr, palBufferConfig.get());
        ret) {
        if (attr->bus_addr) {
            free(attr->bus_addr);
            attr->bus_addr = nullptr;
        }
        LOG(ERROR) << __func__ << mLogPrefix
                   << " pal_stream_set_buffer_size failed!!! ret:" << std::to_string(ret);
        ::pal_stream_close(mPalHandle);
        mPalHandle = nullptr;
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_STATE);
    }

    std::get<MMapPlayback>(mExt).setPalHandle(mPalHandle);

    const auto frameSize = getFrameSizeInBytes(
            mMixPortConfig.format.value(), mMixPortConfig.channelMask.value());
    int32_t ret = std::get<MMapPlayback>(mExt).createMMapBuffer(frameSize, fd, burstSizeFrames,
                                                                flags, bufferSizeFrames);
    if (ret != 0) {
        if (attr->bus_addr) {
            free(attr->bus_addr);
            attr->bus_addr = nullptr;
        }
        LOG(ERROR) << __func__ << mLogPrefix << " create MMap buffer failed!";
        ::pal_stream_close(mPalHandle);
        mPalHandle = nullptr;
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_STATE);
    }

    LOG(INFO) << __func__ << mLogPrefix << ": stream is configured";

    if (mUseCachedVolume) {
        applyVolume();
    }

    return ndk::ScopedAStatus::ok();
}

// end of methods called from IModule

// start of DriverInterface Methods

::android::status_t StreamOutPrimary::init() {
    return ::android::OK;
}

::android::status_t StreamOutPrimary::drain(StreamDescriptor::DrainMode mode) {
    if (!mPalHandle) {
        LOG(WARNING) << __func__ << mLogPrefix << ": stream is not configured";
        return ::android::OK;
    }
    // drain is stop for mmap
    if (mTag == Usecase::MMAP_PLAYBACK) {
        // drain is stop for mmap
        return stopMMAP();
    }

    auto palDrainMode =
            mode == StreamDescriptor::DrainMode::DRAIN_ALL
                    ? PAL_DRAIN
                    : PAL_DRAIN_PARTIAL;
    if (int32_t ret = ::pal_stream_drain(mPalHandle, palDrainMode); ret) {
        LOG(ERROR) << __func__ << mLogPrefix << " failed to drain the stream, ret:" << ret;
        return ret;
    }
    LOG(DEBUG) << __func__ << mLogPrefix << " drained ";
    return ::android::OK;
}

::android::status_t StreamOutPrimary::flush() {
    if (!mPalHandle) {
        LOG(WARNING) << __func__ << mLogPrefix << ": stream is not configured ";
        return ::android::OK;
    }

    if (mTag == Usecase::MMAP_PLAYBACK) {
        // flush is stop for mmap
        return stopMMAP();
    }

    if (!mHwFlushSupported) {
        LOG(DEBUG) << __func__ << mLogPrefix << " unsupported operation!!, Hence ignored";
        return ::android::OK;
    }

    // to be precise or accurate w.r.t to frames consumed
    // before flush operation, we would fetch latest frames
    // and cache it.
    if (mTag == Usecase::COMPRESS_OFFLOAD_PLAYBACK) {
        std::get<CompressPlayback>(mExt).getPositionInFrames(mPalHandle);
    } else if (mTag == Usecase::PCM_OFFLOAD_PLAYBACK) {
        std::get<PcmOffloadPlayback>(mExt).getPositionInFrames(mPalHandle);
    }
    int32_t ret = 0;
    /* during a seek operation when the seekbar is moved to a new
    time stamp the existing buffer must be flushed and new or latest audio frame must
    be sent into the buffer to, remove the older seekbar position data remove the current data
    using pal_stream_flush */
    if (ret = ::pal_stream_flush(mPalHandle); ret) {
        LOG(ERROR) << __func__ << mLogPrefix << " failed to flush the stream, ret:" << ret;
        return ret;
    }
    LOG(VERBOSE) << " pal_stream_flush: status: " << ret;
    // after flush operation
    if (mTag == Usecase::COMPRESS_OFFLOAD_PLAYBACK) {
        std::get<CompressPlayback>(mExt).onFlush();
    } else if (mTag == Usecase::PCM_OFFLOAD_PLAYBACK) {
        std::get<PcmOffloadPlayback>(mExt).onFlush();
    }

    LOG(DEBUG) << __func__ << mLogPrefix;
    return ::android::OK;
}

::android::status_t StreamOutPrimary::pause() {
    if (!mPalHandle) {
        LOG(WARNING) << __func__ << mLogPrefix << ": stream is not configured ";
        return ::android::OK;
    }
    if (mTag == Usecase::MMAP_PLAYBACK) {
        // pause is stop for mmap
        return stopMMAP();
    }

    if (!mHwPauseSupported) {
        LOG(DEBUG) << __func__ << mLogPrefix << " unsupported operation!!, Hence ignored";
        return ::android::OK;
    }  else {
        LOG(DEBUG) << " Hw pause support: " << mHwPauseSupported;
    }
    // AAUdio/mmap triggres stop for pause, so we can ignore here
    if (mTag == Usecase::LOW_LATENCY_PLAYBACK || mTag == Usecase::ULL_PLAYBACK ||
                       mTag == Usecase::MMAP_PLAYBACK ) {
        LOG(VERBOSE) << __func__ << mLogPrefix << " unsupported operation!!, Hence ignored";
        return ::android::OK;
    }
    int32_t ret = 0;
    if (ret = pal_stream_pause(mPalHandle); ret) {
        LOG(ERROR) << __func__ << mLogPrefix
                   << " failed to pause the stream, ret:" << std::to_string(ret);
        return ret;
    }
    mIsPaused = true;
    LOG(DEBUG) << __func__ << mLogPrefix << " pal_stream_pause: status: " << ret;
    return ::android::OK;
}

void StreamOutPrimary::resume() {
    if (mTag == Usecase::MMAP_PLAYBACK) {
        if (int32_t ret = pal_stream_start(mPalHandle); ret) {
            LOG(ERROR) << __func__ << mLogPrefix << " failed to start the stream, ret:" << ret;
        }
    } else {
        if (int32_t ret = ::pal_stream_resume(mPalHandle); ret) {
            LOG(ERROR) << __func__ << mLogPrefix << " failed to resume the stream, ret:" << ret;
        }
    }
    LOG(DEBUG) << __func__ << mLogPrefix;
    mIsPaused = false;
}

::android::status_t StreamOutPrimary::standby() {
    if (!mPalHandle) {
        LOG(WARNING) << __func__ << mLogPrefix << ": stream is not configured ";
        return ::android::OK;
    }

    if (mTag == Usecase::MMAP_PLAYBACK) {
       if (AudioExtension::getInstance().out_power_policy == POWER_POLICY_STATUS_OFFLINE) {
            return stopMMAP();
       } else {
            return ::android::OK;
       }
    }

    shutdown_I();
    LOG(DEBUG) << __func__ << mLogPrefix;
    return ::android::OK;
}

::android::status_t StreamOutPrimary::start() {
    // hardware is expected to up on start
    // but we are doing on first write
    LOG(DEBUG) << __func__ << mLogPrefix;
    if (!mPlatform.isSoundCardUp()) {
        LOG(ERROR) << __func__ << mLogPrefix << "Sound card is offline, returning...\n";
        return -EINVAL;
    }

    if (AudioExtension::getInstance().out_power_policy == POWER_POLICY_STATUS_OFFLINE) {
        LOG(ERROR) << "POWER POLICY OFFLINE please try again\n";
        return -EINVAL;
    }
    if (mTag == Usecase::MMAP_PLAYBACK) {
        return startMMAP();
    }

    if (mPalHandle && mIsPaused) {
        resume();
    }
    return ::android::OK;
}

::android::status_t StreamOutPrimary::transfer(void* buffer, size_t frameCount,
                                               size_t* actualFrameCount, int32_t* latencyMs) {
    if (AudioExtension::getInstance().out_power_policy == POWER_POLICY_STATUS_OFFLINE) {
        LOG(ERROR) << "POWER POLICY OFFLINE please try again\n";
        return -EINVAL;
    }
    uint64_t signed_frames = 0;
    uint64_t written_frames = 0;
    uint64_t kernel_frames = 0;
    uint64_t dsp_frames = 0;
    uint64_t bt_extra_frames = 0;
    uint64_t kernel_buffer_size = 0;
    if (!mPalHandle) {
        // configure on first transfer or after stand by
        configure();
        if (!mPalHandle) {
            LOG(ERROR) << __func__ << mLogPrefix << ": failed to configure";
            *actualFrameCount = frameCount;
            return onWriteError(frameCount);
        }
    }

    if (mIsPaused) {
        resume();
    }

    if (mTag == Usecase::COMPRESS_OFFLOAD_PLAYBACK) {
        /**
         * upon partial drain, gapless metadata resets in tinycompress.
         * if there is a write after that, we would need configure the gapless
         * gain.
         */
        auto& compressPlayback = std::get<CompressPlayback>(mExt);
        // configure gapless based on property gaplessoffload
        const std::string gaplessOffloadProp = "audio.offload.gapless.enabled";
        if (property_get_bool(gaplessOffloadProp.c_str(), false)) {
            LOG(INFO) << " Supports gapless offload configuring gaplessMetadata";
            if (!(compressPlayback.isGaplessConfigured())) {
                compressPlayback.configureGapless(mPalHandle);
            }
        }
    }
    if (frameCount == 0) {
        *actualFrameCount = 0;
        return burstZero();
    }

    /*
     * Publish this write as in-flight and take a local copy of the handle under one
     * lock, so that a concurrent shutdown_I() on another thread waits for the write
     * to finish rather than closing the PAL stream while it is still being
     * dereferenced. Both must happen under the same lock, otherwise the close could
     * complete between them and leave palHandle dangling. The write calls below stay
     * outside the lock: a write is long running and serialising it would stall every
     * other command on this stream. The helpers use mPalHandle/mHapticsPalHandle
     * directly, which stay valid because the in-flight marker holds off the close.
     */
    pal_stream_handle_t* palHandle = nullptr;
    {
        std::lock_guard<std::mutex> guard(mWriteStateMutex);
        if (mClosing || !mPalHandle) {
            LOG(WARNING) << __func__ << mLogPrefix << ": stream is closing, skipping write";
            return ::android::INVALID_OPERATION;
        }
        palHandle = mPalHandle;
        mWriteInFlight = true;
    }

    pal_buffer palBuffer{};
    palBuffer.buffer = static_cast<uint8_t*>(buffer);
    palBuffer.size = frameCount * mFrameSizeBytes;

    ssize_t bytesWritten;
    if (mBufferFormatConverter.has_value()) {
        bytesWritten = convertBufferAndWrite(buffer, frameCount);
    } else if (mTag == Usecase::HAPTICS_PLAYBACK && mHapticsPalHandle) {
        bytesWritten = hapticsWrite(buffer, frameCount);
    } else {
        bytesWritten = ::pal_stream_write(palHandle, &palBuffer);
    }

    /*
     * Released before any path that can reach shutdown_I() on this thread, such as
     * onWriteError() below, otherwise the wait in shutdown_I() would deadlock on a
     * write this same thread is reporting as in-flight.
     */
    {
        std::lock_guard<std::mutex> guard(mWriteStateMutex);
        mWriteInFlight = false;
    }
    mWriteDoneCv.notify_all();

    if (bytesWritten < 0) {
        LOG(ERROR) << __func__ << mLogPrefix << " write failed, ret: " << bytesWritten;
       *actualFrameCount = frameCount;
       if (mTag == Usecase::COMPRESS_OFFLOAD_PLAYBACK) {
           *actualFrameCount = 0;
       }
       return onWriteError(frameCount);
    }

    *actualFrameCount = static_cast<size_t>(bytesWritten / mFrameSizeBytes);
    /* This adjustment accounts for buffering after app processor
    * It is based on estimated DSP latency per use case, rather than exact.
    */

    dsp_frames = GetRenderLatency(getAddress()) * (getStreamContext().getSampleRate()) / 1000000LL;
    mBytesWritten += bytesWritten;
    struct BufferConfig BufferConfig_ = getBufferConfig();
    written_frames = mBytesWritten / mFrameSizeBytes;
    kernel_buffer_size = BufferConfig_.bufferSize * BufferConfig_.bufferCount;
    kernel_frames = kernel_buffer_size / mFrameSizeBytes;
    if (written_frames >= (kernel_frames + dsp_frames))
        signed_frames = written_frames - (kernel_frames + dsp_frames);
#ifdef VERY_VERBOSE_LOGGING
    LOG(VERBOSE) << __func__ << mLogPrefix << ": byteswritten: " << bytesWritten;
#endif

    // Todo findout write latency
    *latencyMs = mContext.getNominalLatencyMs();
    if (hasBluetoothDevice(mConnectedDevices)) {
        const auto& btlatencyMs = mPlatform.getBluetoothLatencyMs(mConnectedDevices);
        *latencyMs += btlatencyMs;
    }
#ifdef VERY_VERBOSE_LOGGING
    LOG(DEBUG) << "signed frames " << signed_frames << " written frames "<< written_frames
    << " kernel frames " << kernel_frames << " dsp frames " << dsp_frames;
#endif
    return ::android::OK;
}

::android::status_t StreamOutPrimary::convertBufferAndWrite(const void* buffer, size_t frameCount) {
    auto& converter = *mBufferFormatConverter.value();
    if (auto result = converter.convert(buffer, frameCount * mFrameSizeBytes)) {
        pal_buffer palBuffer{};
        palBuffer.buffer = result->first;
        palBuffer.size = result->second;
        ssize_t bytesWritten = ::pal_stream_write(mPalHandle, &palBuffer);
        if (bytesWritten >= 0) {
            bytesWritten = (bytesWritten * converter.getInputBytesPerSample()) /
                           converter.getOutputBytesPerSample();
            return bytesWritten;
        }
    }

    return -EINVAL;
}
::android::status_t StreamOutPrimary::hapticsWrite(const void* buffer, size_t frameCount) {
    int ret = 0;
    bool allocHapticsBuffer = false;
    struct pal_buffer audioBuf;
    struct pal_buffer hapticsBuf;
    size_t srcIndex = 0, audIndex = 0, hapIndex = 0;
    uint8_t channelCount =  getChannelCount(mMixPortConfig.channelMask.value());
    uint8_t bytesPerSample = getPcmSampleSizeInBytes(mMixPortConfig.format.value().pcm);
    uint32_t frameSize = channelCount * bytesPerSample;

    // Calculate Haptics Buffer size

    uint8_t hapticsChannelCount = mHapticsStreamAttributes.out_media_config.ch_info.channels;
    uint32_t hapticsFrameSize = hapticsChannelCount * bytesPerSample;
    uint32_t audioFrameSize = frameSize - hapticsFrameSize;
    uint32_t totalHapticsBufferSize = frameCount * hapticsFrameSize;


    if (!mHapticsBuffer) {
        allocHapticsBuffer = true;
    } else if (mHapticsBufSize < totalHapticsBufferSize) {
        allocHapticsBuffer = true;
        mHapticsBufSize = 0;
    }

    if (allocHapticsBuffer) {
        mHapticsBuffer = std::make_unique<uint8_t[]>(totalHapticsBufferSize);
        if(!mHapticsBuffer) {
            LOG(ERROR) << __func__ << ": Failed to allocate haptic buffer";
            return -ENOMEM;
        }
        mHapticsBufSize = totalHapticsBufferSize;
    }

    audioBuf.buffer = (uint8_t *)buffer;
    audioBuf.size = frameCount * audioFrameSize;
    audioBuf.offset = 0;
    hapticsBuf.buffer  = reinterpret_cast<uint8_t*>(mHapticsBuffer.get());
    hapticsBuf.size = frameCount * hapticsFrameSize;
    hapticsBuf.offset = 0;

    for (size_t i = 0; i < frameCount; i++) {
        memcpy((uint8_t *)(audioBuf.buffer) + audIndex, (uint8_t *)(audioBuf.buffer) + srcIndex,
            audioFrameSize);
        audIndex += audioFrameSize;
        srcIndex += audioFrameSize;

        memcpy((uint8_t *)(hapticsBuf.buffer) + hapIndex, (uint8_t *)(audioBuf.buffer) + srcIndex,
            hapticsFrameSize);
        hapIndex += hapticsFrameSize;
        srcIndex += hapticsFrameSize;
    }

    // write audio data
    ret = ::pal_stream_write(mPalHandle, &audioBuf);
    // write haptics data
    ret = ::pal_stream_write(mHapticsPalHandle, &hapticsBuf);

    return (ret < 0 ? ret :  (frameSize*frameCount));
}

::android::status_t StreamOutPrimary::refinePosition(StreamDescriptor::Reply* reply) {
    if (AudioExtension::getInstance().out_power_policy == POWER_POLICY_STATUS_OFFLINE) {
        LOG(ERROR) << "POWER POLICY OFFLINE please try again\n";
        return -EINVAL;
    }
    if (mTag == Usecase::COMPRESS_OFFLOAD_PLAYBACK) {
        reply->observable.frames = std::get<CompressPlayback>(mExt).getPositionInFrames(mPalHandle);
    } else if (mTag == Usecase::PCM_OFFLOAD_PLAYBACK) {
        reply->observable.frames =
                std::get<PcmOffloadPlayback>(mExt).getPositionInFrames(mPalHandle);
    } else if (mTag == Usecase::MMAP_PLAYBACK) {
        int32_t ret = std::get<MMapPlayback>(mExt).getMMapPosition(&(reply->hardware.frames),
                                                                       &(reply->hardware.timeNs));
        if (ret != 0) {
            LOG(ERROR) << __func__ << mLogPrefix << ": mmap position failed";
            return android::INVALID_OPERATION;
        }

        int64_t totalDelayFrames = 0;
        totalDelayFrames =
                mContext.getNominalLatencyMs() * mMixPortConfig.sampleRate.value().value / 1000;
        reply->observable.frames = (reply->hardware.frames > totalDelayFrames)
                                           ? (reply->hardware.frames - totalDelayFrames)
                                           : 0;
        reply->observable.timeNs = reply->hardware.timeNs;
        LOG(VERBOSE) << __func__ << mLogPrefix << ": hw frames " << reply->hardware.frames
                     << " observable frames " << reply->observable.frames
                     << " time : " << reply->observable.timeNs;
        return ::android::OK;
    } else {
        int64_t totalDelayFrames = 0;
        totalDelayFrames = mContext.getNominalLatencyMs() *
                           mMixPortConfig.sampleRate.value().value / 1000;
        reply->observable.frames = (reply->observable.frames > totalDelayFrames) ?
                                   (reply->observable.frames - totalDelayFrames) : 0;
    }

    // if the stream is connected to any bluetooth device, consider bluetooth encoder latency
    if (hasBluetoothDevice(mConnectedDevices)) {
        const auto& latencyMs = mPlatform.getBluetoothLatencyMs(mConnectedDevices);
        const auto& sampleRate = mMixPortConfig.sampleRate.value().value;
        const auto btExtraFrames = latencyMs * sampleRate / 1000;
        // Todo, Check do we want to consider this for MMAP usecase
        reply->observable.frames = (reply->observable.frames > btExtraFrames) ?
                                   (reply->observable.frames - btExtraFrames) : 0;
        reply->latencyMs += latencyMs;
    }
    reply->observable.timeNs = ::android::uptimeNanos();
    LOG(VERBOSE) <<__func__ << mLogPrefix << " observable.frames: " << reply->observable.frames;

    return ::android::OK;
}

void StreamOutPrimary::shutdown() {
    shutdown_I();

    if (hasOutputVoipRxFlag(mMixPortConfig.flags.value())) {
        if (auto telephony = mContext.getTelephony().lock()) {
            telephony->onVoipPlaybackClose();
        }
    }
}

// end of DriverInterface Methods

// start of PlatformStreamCallback methods

void StreamOutPrimary::onTransferReady() {
    publishTransferReady();
}

void StreamOutPrimary::onDrainReady() {
    publishDrainReady();
}

void StreamOutPrimary::onError() {
    publishError();
}

// end of PlatformStreamCallback methods

// start of IStreamOut Methods
ndk::ScopedAStatus StreamOutPrimary::updateOffloadMetadata(
        const AudioOffloadMetadata& in_offloadMetadata) {
    if (isClosed()) {
        LOG(ERROR) << __func__ << mLogPrefix << ": stream was closed";
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_STATE);
    }
    if (!mOffloadInfo.has_value()) {
        LOG(ERROR) << __func__ << mLogPrefix << ": not a compressed offload stream";
        return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
    }
    if (in_offloadMetadata.sampleRate < 0) {
        LOG(ERROR) << __func__ << mLogPrefix
                   << ": invalid sample rate value: " << in_offloadMetadata.sampleRate;
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }
    if (in_offloadMetadata.averageBitRatePerSecond < 0) {
        LOG(ERROR) << __func__ << mLogPrefix
                   << ": invalid average BPS value: " << in_offloadMetadata.averageBitRatePerSecond;
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }
    if (in_offloadMetadata.delayFrames < 0) {
        LOG(ERROR) << __func__ << mLogPrefix
                   << ": invalid delay frames value: " << in_offloadMetadata.delayFrames;
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }
    if (in_offloadMetadata.paddingFrames < 0) {
        LOG(ERROR) << __func__ << mLogPrefix
                   << ": invalid padding frames value: " << in_offloadMetadata.paddingFrames;
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }
    if (mTag != Usecase::COMPRESS_OFFLOAD_PLAYBACK) {
        LOG(WARNING) << __func__ << mLogPrefix << ": expected CompressOffloadPlayback instead of "
                     << mTagName;
        return ndk::ScopedAStatus::ok();
    }

    mOffloadMetadata = in_offloadMetadata;

    if (mTag == Usecase::COMPRESS_OFFLOAD_PLAYBACK) {
        std::get<CompressPlayback>(mExt).updateOffloadMetadata(mOffloadMetadata.value());
    }

    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus StreamOutPrimary::getHwVolume(std::vector<float>* _aidl_return) {
    if (!mHwVolumeSupported) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
    }
    *_aidl_return = mVolumes;
    LOG(VERBOSE) << __func__ << mLogPrefix << ::android::internal::ToString(mVolumes);
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus StreamOutPrimary::applyVolume() {
    if (!mPalHandle) {
        return ndk::ScopedAStatus::ok();
    }

    std::vector<float> effective(mVolumes.size());
    for (size_t i = 0; i < mVolumes.size(); i++) {
        const float portVol = mPortVolumes.empty()
                                      ? 1.0f
                                      : mPortVolumes[i < mPortVolumes.size() ? i : 0];
        effective[i] = mVolumes[i] * portVol;
    }

    if (int32_t ret = mPlatform.setVolume(mPalHandle, effective); ret) {
        LOG(ERROR) << __func__ << mLogPrefix << " failed to set volume";
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_STATE);
    }

    LOG(DEBUG) << __func__ << mLogPrefix << " stream "
               << ::android::internal::ToString(mVolumes) << " port "
               << ::android::internal::ToString(mPortVolumes) << " applied "
               << ::android::internal::ToString(effective);
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus StreamOutPrimary::setPortVolume(const std::vector<float>& in_channelVolumes) {
    if (!mHwVolumeSupported) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
    }

    if (in_channelVolumes.empty()) {
        LOG(ERROR) << __func__ << mLogPrefix << " empty port volume";
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }

    if (!std::all_of(in_channelVolumes.begin(), in_channelVolumes.end(),
                     [](float vol) { return (vol >= 0.0f && vol <= 1.0f); })) {
        LOG(ERROR) << __func__ << mLogPrefix << " out of range port volume "
                   << ::android::internal::ToString(in_channelVolumes);
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }

    mPortVolumes = in_channelVolumes;
    mUseCachedVolume = true;

    if (!mPalHandle) {
        LOG(DEBUG) << __func__ << mLogPrefix << " cache port volume "
                   << ::android::internal::ToString(in_channelVolumes);
        return ndk::ScopedAStatus::ok();
    }

    return applyVolume();
}

ndk::ScopedAStatus StreamOutPrimary::setHwVolume(const std::vector<float>& in_channelVolumes) {
    struct str_parms* hfp_parms = nullptr;
    std::string kvpairs = "";
    if (!mHwVolumeSupported) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
    }

    if (mVolumes.size() != in_channelVolumes.size()) {
        LOG(ERROR) << __func__ << mLogPrefix << " channel count mismatch with port, expected "
                   << mVolumes.size() << " got " << in_channelVolumes.size();
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }

    auto isVolumeInRange = [](const std::vector<float>& volumes) {
        return std::all_of(volumes.begin(), volumes.end(),
                           [](float vol) { return (vol >= 0.0f && vol <= 1.0f); });
    };

    if (!isVolumeInRange(in_channelVolumes)) {
        LOG(ERROR) << __func__ << mLogPrefix << " out of range volume "
                   << ::android::internal::ToString(in_channelVolumes);
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }

    mVolumes = in_channelVolumes;
    mStreamVolumeProgrammed = true;

    if (!mPalHandle) {
        mUseCachedVolume = true;
        LOG(DEBUG) << __func__ << mLogPrefix << " cache volume "
                   << ::android::internal::ToString(in_channelVolumes);
        if (busAddr.compare("BUS03_PHONE") == 0) {
            LOG(DEBUG) << "In call volume change triggered - trying to set hfp volume";
            kvpairs = "hfp_volume=" + std::to_string(in_channelVolumes[0]) + ";";
            hfp_parms = str_parms_create_str(kvpairs.c_str());
            mAudExt.mHfpExtension->audio_extn_hfp_set_parameters(hfp_parms);
            LOG(DEBUG) << __func__ << "HFP volume" << in_channelVolumes[0];
            "set to Downlink Stream";
        }
        return ndk::ScopedAStatus::ok();
    }

    return applyVolume();
}

ndk::ScopedAStatus StreamOutPrimary::getPlaybackRateParameters(AudioPlaybackRate* _aidl_return) {
    if (AudioExtension::getInstance().out_power_policy == POWER_POLICY_STATUS_OFFLINE) {
        LOG(ERROR) << "POWER POLICY OFFLINE please try again\n";
       return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
    }
    if (!mPlatform.usecaseSupportsOffloadSpeed(mTag)) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
    }

    LOG(DEBUG) << __func__ << mPlaybackRate.toString();
    *_aidl_return = mPlaybackRate;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus StreamOutPrimary::setPlaybackRateParameters(
        const AudioPlaybackRate& in_playbackRate) {
    auto ret = mPlatform.setPlaybackRate(mPalHandle, mTag, in_playbackRate);
    if (PlaybackRateStatus::SUCCESS == ret) {
        mPlaybackRate = in_playbackRate;
        LOG(DEBUG) << __func__ << mPlaybackRate.toString();
        return ndk::ScopedAStatus::ok();
    } else if (PlaybackRateStatus::UNSUPPORTED == ret) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
    }

    return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
}

// end of IStreamOut Methods

// start of StreamCommonInterface Methods

ndk::ScopedAStatus StreamOutPrimary::updateMetadataCommon(const Metadata& metadata) {
    if (isClosed()) {
        LOG(ERROR) << __func__ << mLogPrefix << ": stream was closed";
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_STATE);
    }

    if (metadata.index() != mMetadata.index()) {
        LOG(FATAL) << __func__ << mLogPrefix << ": changing metadata variant is not allowed";
    }
    mMetadata = metadata;

    if (mTag == Usecase::COMPRESS_OFFLOAD_PLAYBACK) {
        auto& compressPlayback = std::get<CompressPlayback>(mExt);
        compressPlayback.updateSourceMetadata(std::get<SourceMetadata>(mMetadata));
    }
    int callState = mPlatform.getCallState();
    int callMode = mPlatform.getCallMode();
    bool voiceActive = ((callState == 2) || (callMode == 2));

    StreamOutPrimary::sourceMetadata_mutex_.lock();
    setAggregateSourceMetadata(voiceActive);
    StreamOutPrimary::sourceMetadata_mutex_.unlock();

    return ndk::ScopedAStatus::ok();
}

int32_t StreamOutPrimary::setAggregateSourceMetadata(bool voiceActive) {
    ssize_t track_count_total = 0;

    std::vector<playback_track_metadata_t> total_tracks;
    source_metadata_t btSourceMetadata;

    ModulePrimary::outListMutex.lock();
    std::vector<std::weak_ptr<StreamOut>>& outStreams = ModulePrimary::getOutStreams();
    if (voiceActive || outStreams.empty()) {
        ModulePrimary::outListMutex.unlock();
        return 0;
    }
    auto removeStreams = [&](std::weak_ptr<StreamOut> streamOut) -> bool {
        if (!streamOut.lock()) return true;
        return streamOut.lock()->isClosed();
    };
    outStreams.erase(std::remove_if(outStreams.begin(), outStreams.end(), removeStreams),
                     outStreams.end());

    LOG(VERBOSE) << __func__ << mLogPrefix << " out streams not empty size is " << outStreams.size();

    for (auto it = outStreams.begin(); it < outStreams.end(); it++) {
        if (it->lock() && !it->lock()->isClosed()) {
            ::aidl::android::hardware::audio::common::SourceMetadata srcMetadata;
            it->lock()->getMetadata(srcMetadata);
            track_count_total += srcMetadata.tracks.size();
        } else {
        }
    }
    LOG(VERBOSE) << __func__ << mLogPrefix << " out streams size after deleting : " << outStreams.size()
                 << " total track count " << track_count_total;

    if (track_count_total <= 0) {
        ModulePrimary::outListMutex.unlock();
        return 0;
    }

    total_tracks.resize(track_count_total);
    btSourceMetadata.track_count = track_count_total;
    btSourceMetadata.tracks = total_tracks.data();

    int32_t totalTracks = 0;
    for (auto it = outStreams.begin(); it != outStreams.end(); it++) {
        ::aidl::android::hardware::audio::common::SourceMetadata srcMetadata;
        if (it->lock()) {
            it->lock()->getMetadata(srcMetadata);
            for (auto& item : srcMetadata.tracks) {
                // check tracks size in this stream metadata not to exceed total count
                if (totalTracks >= track_count_total) {
                    break;
                }

                /* currently after cs call ends, we are getting metadata as
                * usage voice and content speech, this is causing BT to again
                * open call session, so added below check to send metadata of
                * voice only if call is active, else discard it
                */

                if (!voiceActive && (mPlatform.getCallMode() != 3) &&
                    (AUDIO_USAGE_VOICE_COMMUNICATION == static_cast<audio_usage_t>(item.usage)) &&
                    (AUDIO_CONTENT_TYPE_SPEECH ==
                     static_cast<audio_content_type_t>(item.contentType))) {
                    btSourceMetadata.track_count--;
                } else {
                    btSourceMetadata.tracks->usage = static_cast<audio_usage_t>(item.usage);
                    btSourceMetadata.tracks->content_type =
                            static_cast<audio_content_type_t>(item.contentType);
                    LOG(VERBOSE) << __func__ << mLogPrefix << " source metadata usage is "
                                 << btSourceMetadata.tracks->usage << " content is "
                                 << btSourceMetadata.tracks->content_type;
                   ++btSourceMetadata.tracks;
                }
                ++totalTracks;
            }
        }
    }
    btSourceMetadata.tracks = total_tracks.data();
    pal_set_param(PAL_PARAM_ID_SET_SOURCE_METADATA, (void*)&btSourceMetadata, 0);
    ModulePrimary::outListMutex.unlock();
    return 0;
}

ndk::ScopedAStatus StreamOutPrimary::getVendorParameters(
        const std::vector<std::string>& in_ids, std::vector<VendorParameter>* _aidl_return) {
    if (mTag == Usecase::COMPRESS_OFFLOAD_PLAYBACK) {
        auto& compressPlayback = std::get<CompressPlayback>(mExt);
        return compressPlayback.getVendorParameters(in_ids, _aidl_return);
    }

    for (const auto& id : in_ids) {
        if (id == Parameters::kSupportsHwSuspend) {
            if (mTag == Usecase::LOW_LATENCY_PLAYBACK) {
                _aidl_return->push_back(makeVendorParameter(id, "1"));
            }
        } else if (id == Parameters::kIsDirectPCMTrack) {
            if (mTag == Usecase::PCM_OFFLOAD_PLAYBACK) {
                _aidl_return->push_back(makeVendorParameter(id, "true"));
            }
        }
    }

    if (in_ids.size() != _aidl_return->size())
        return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus StreamOutPrimary::setVendorParameters(
        const std::vector<VendorParameter>& in_parameters, bool in_async) {
    if (mTag == Usecase::COMPRESS_OFFLOAD_PLAYBACK) {
        auto& compressPlayback = std::get<CompressPlayback>(mExt);
        return compressPlayback.setVendorParameters(in_parameters, in_async);
    }
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus StreamOutPrimary::addEffect(
        const std::shared_ptr<::aidl::android::hardware::audio::effect::IEffect>& in_effect) {
    if (in_effect == nullptr) {
        LOG(VERBOSE) << __func__ << mLogPrefix << ": null effect";
    } else {
        LOG(VERBOSE) << __func__ << mLogPrefix << ": effect Binder" << in_effect->asBinder().get();
    }
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus StreamOutPrimary::removeEffect(
        const std::shared_ptr<::aidl::android::hardware::audio::effect::IEffect>& in_effect) {
    if (in_effect == nullptr) {
        LOG(VERBOSE) << __func__ << mLogPrefix << ": null effect";
    } else {
        LOG(VERBOSE) << __func__ << mLogPrefix << ": effect Binder" << in_effect->asBinder().get();
    }
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

// end of StreamCommonInterface Methods
void StreamOutPrimary::updatePalDeviceForBusAddr(struct pal_device* devices, uint32_t numDevices,
                               std::string busAddressString) {
    if (!devices) {
        LOG(ERROR) << __func__ << "invalid input paramter";
        return;
    }
    bool isMirrorDevice = (std::string::npos != busAddressString.find("MIRROR")) ? true : false;
    bool isdeviceavaliable = false;
    LOG(DEBUG) << "device: " << devices << "num devices: "<< numDevices;
    std::unordered_map<std::string, pal_device_id_t> busAddressMap = {
            {"BUS08_FRONT_PASSENGER", PAL_DEVICE_OUT_A2B_SPKR},
            {"BUS16_REAR_SEAT", PAL_DEVICE_OUT_A2B2_SPKR}};
    const auto& mirrordevices = mPlatform.getMirrorDevices();
    const mirrorDevice* matchedDev = nullptr;
    for (const auto& dev : mirrordevices) {
        isdeviceavaliable = (busAddressString == dev.src);
        if(isdeviceavaliable) {
            matchedDev = &dev;
            break;
       }
    }
    if (isdeviceavaliable && matchedDev) {
        for (uint32_t devIdx = 0; devIdx < numDevices; devIdx++) {
            if (devIdx >= matchedDev->dst.size()) {
                LOG(ERROR) << __func__ << " dst index out of range for mirror device: " << busAddressString;
                return;
            }
            auto it = busAddressMap.find(matchedDev->dst[devIdx]);
            if (it != busAddressMap.end()) {
                devices[devIdx].id = it->second;
            } else {
                LOG(ERROR) << __func__ << "unknown bus address: " << busAddressString;
                return;  // or some other default value
            }
        }
    }
    else{
        for (uint32_t devIdx = 0; devIdx < numDevices; devIdx++) {
            auto it = busAddressMap.find(busAddressString);
            if (it != busAddressMap.end()) {
                devices[devIdx].id = it->second;
            } else {
                LOG(ERROR) << __func__ << "unknown bus address: " << busAddressString;
                return;  // or some other default value
            }
        }
    }
    return;
}
size_t StreamOutPrimary::getPlatformDelay() const noexcept {
    return 0;
}

::android::status_t StreamOutPrimary::onWriteError(const size_t sleepFrameCount) {
    shutdown_I();
    if (mTag == Usecase::COMPRESS_OFFLOAD_PLAYBACK) {
        // return error for offload, so that FW sends data again
        LOG(ERROR) << __func__ << mLogPrefix << ": cannot afford write failure";
        return ::android::DEAD_OBJECT;
    }
    auto& sampleRate = mMixPortConfig.sampleRate.value().value;
    if (sampleRate == 0) {
        LOG(ERROR) << __func__ << mLogPrefix << ": cannot afford write failure, sampleRate is zero";
        return ::android::UNEXPECTED_NULL;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds((sleepFrameCount * 1000) / sampleRate));
    LOG(WARNING) << __func__ << mLogPrefix << ": ignoring this write";
    return ::android::OK;
}

void StreamOutPrimary::configure() {
    if(hasOutputMMapFlag(mMixPortConfig.flags.value())){
        // this API doesn't handle for MMAP
        return;
    }
    const auto startTime = std::chrono::steady_clock::now();
    std::unique_ptr<pal_channel_info> palNonHapticChannelInfo;
    std::unique_ptr<pal_channel_info> palHapticChannelInfo;
    AudioChannelLayout channelLayout;
    AudioChannelLayout hapticChannelLayout;
    auto attr = mPlatform.getPalStreamAttributes(mMixPortConfig, false);
    char audio_boot_prop[PROPERTY_VALUE_MAX] = {0};

    if (!attr) {
        LOG(ERROR) << __func__ << mLogPrefix << " no pal attributes found";
        return;
    }
    attr->bus_addr = "";
    if (!mConnectedDevices.empty()) {
         std::string deviceAddress =  mConnectedDevices[0].address.get<AudioDeviceAddress::Tag::id>();
         LOG(INFO) << __func__ << " configure(): deviceAddress " << deviceAddress;
         busAddr = deviceAddress;
         bool isBusType = (std::string::npos != deviceAddress.find("BUS")) ? true : false;
         if (isBusType){
             attr->bus_addr = new char[deviceAddress.length() + 1];
             strlcpy(attr->bus_addr,deviceAddress.c_str(),deviceAddress.length() + 1);
         }
    } else {
         LOG(DEBUG) << __func__ << mLogPrefix << ": connected device empty";
    }
    if (mTag == Usecase::DEEP_BUFFER_PLAYBACK || mTag == Usecase::PRIMARY_PLAYBACK) {
        attr->type = PAL_STREAM_DEEP_BUFFER;
    } else if (mTag == Usecase::LOW_LATENCY_PLAYBACK) {
        attr->type = PAL_STREAM_LOW_LATENCY;
        auto countProxyDevices = std::count_if(mConnectedDevices.cbegin(), mConnectedDevices.cend(),
                                                isIPDevice);
        if (countProxyDevices > 0) {
            attr->type = PAL_STREAM_PROXY;
            attr->info.opt_stream_info.rx_proxy_type = PAL_STREAM_PROXY_RX_WFD;
            LOG(INFO) << __func__ << mLogPrefix << ": proxy playback on IPV4";
        }
    } else if (mTag == Usecase::COMPRESS_OFFLOAD_PLAYBACK) {
        attr->type = PAL_STREAM_COMPRESSED;
    } else if (mTag == Usecase::MEDIA_PLAYBACK) {
        attr->type = PAL_STREAM_PLAYBACK_BUS;
     } else if (mTag == Usecase::MIRROR_PLAYBACK) {
        attr->type = PAL_STREAM_PLAYBACK_BUS;
    } else if (mTag == Usecase::NAV_GUIDANCE_PLAYBACK) {
        attr->type = PAL_STREAM_PLAYBACK_BUS;
    } else if (mTag == Usecase::SYS_NOTIFICATION_PLAYBACK) {
        attr->type = PAL_STREAM_PLAYBACK_BUS;
    } else if (mTag == Usecase::ALERTS_PLAYBACK) {
        attr->type = PAL_STREAM_PLAYBACK_BUS;
    } else if (mTag == Usecase::PHONE_PLAYBACK) {
        attr->type = PAL_STREAM_PLAYBACK_BUS;
    } else if (mTag == Usecase::FRONT_PASSANGER_PLAYBACK) {
        attr->type = PAL_STREAM_PLAYBACK_BUS;
    } else if (mTag == Usecase::REAR_SEAT_PLAYBACK) {
        attr->type = PAL_STREAM_PLAYBACK_BUS;
    } else if (mTag == Usecase::PCM_OFFLOAD_PLAYBACK) {
        attr->type = PAL_STREAM_PCM_OFFLOAD;
    } else if (mTag == Usecase::VOIP_PLAYBACK) {
        attr->type = PAL_STREAM_VOIP_RX;
    } else if (mTag == Usecase::SPATIAL_PLAYBACK) {
        attr->type = PAL_STREAM_SPATIAL_AUDIO;
    } else if (mTag == Usecase::ULL_PLAYBACK) {
        attr->type = PAL_STREAM_ULTRA_LOW_LATENCY;
    } else if (mTag == Usecase::IN_CALL_MUSIC) {
        attr->type = PAL_STREAM_VOICE_CALL_MUSIC;
        attr->info.incall_music_info.local_playback = mPlatform.getInCallMusicState();
    } else if (mTag == Usecase::HAPTICS_PLAYBACK) {
        attr->type = PAL_STREAM_LOW_LATENCY;
        channelLayout = AudioChannelLayout::make<AudioChannelLayout::Tag::layoutMask>
           (mMixPortConfig.channelMask.value().get<AudioChannelLayout::Tag::layoutMask>() & ~ (AudioChannelLayout::LAYOUT_HAPTIC_AB));
        LOG(DEBUG) << __func__ << " pal channel info for haptics data stream "
               << channelLayout.toString();
        palNonHapticChannelInfo = PlatformConverter::getPalChannelInfoForChannelCount(
          getChannelCount(channelLayout));
        attr->out_media_config.ch_info = *(palNonHapticChannelInfo);
        if (palNonHapticChannelInfo == nullptr) {
            LOG(ERROR) << __func__ << " failed to find corresponding pal channel info for "
               << channelLayout.toString();
            return ;
        }
    } else {
        LOG(ERROR) << __func__ << mLogPrefix << " invalid usecase to configure";
        return;
    }

    LOG(VERBOSE) << __func__ << mLogPrefix << " assigned pal stream type:" << attr->type;

    auto palDevices =
            mPlatform.configureAndFetchPalDevices(mMixPortConfig, mTag, mConnectedDevices);
    if (!palDevices.size()) {
        LOG(ERROR) << __func__ << mLogPrefix << " no connected devices on stream!!";
        return;
    }
    LOG(DEBUG) << __func__ << "pal device id: " << (palDevices.data())->id;
    updatePalDeviceForBusAddr(palDevices.data(), palDevices.size(), busAddr);
    LOG(DEBUG) << "updatePalDeviceForBusAddr - pal device id: " << (palDevices.data())->id;
    uint64_t cookie = reinterpret_cast<uint64_t>(this);
    pal_stream_callback palFn = nullptr;
    if (mTag == Usecase::COMPRESS_OFFLOAD_PLAYBACK) {
        auto& compressPlayback = std::get<CompressPlayback>(mExt);
        cookie = reinterpret_cast<uint64_t>(&compressPlayback);
        palFn = CompressPlayback::palCallback;
        /* TODO check any dynamic update as per offload metadata or source
         * metadata */
        if (mOffloadInfo.value().bitWidth != 0) {
            attr->out_media_config.bit_width = mOffloadInfo.value().bitWidth;
        }
        attr->flags = static_cast<pal_stream_flags_t>(PAL_STREAM_FLAG_NON_BLOCKING);
    }
    if (mTag == Usecase::ULL_PLAYBACK) {
        attr->flags = static_cast<pal_stream_flags_t>(PAL_STREAM_FLAG_MMAP);
    }

    const auto palOpenApiStartTime = std::chrono::steady_clock::now();
    if (int32_t ret = ::pal_stream_open(attr.get(), palDevices.size(), palDevices.data(), 0,
                                        nullptr, palFn, cookie, &(this->mPalHandle));
        ret) {
        LOG(ERROR) << __func__ << mLogPrefix << " pal stream open failed!!! ret:" << ret;
        mPalHandle = nullptr;
        return;
    }
    requestFocus();
    if (mUseCachedVolume) {
        applyVolume();
    }

    if (mTag == Usecase::COMPRESS_OFFLOAD_PLAYBACK || mTag == Usecase::PCM_OFFLOAD_PLAYBACK) {
        //get volume from primary media playback stream
        ModulePrimary::outListMutex.lock();
        auto &outStreams = ModulePrimary::getOutStreams();
        for (auto itr = outStreams.begin(); itr != outStreams.end(); ) {
            if (itr->expired()) {
                itr = outStreams.erase(itr);
            } else {
                auto stream = itr->lock();
                if (stream) {
                    auto streamOutPrimary = std::static_pointer_cast<StreamOutPrimary>(stream);
                    std::vector<float> Volumes;
                    int iter_channel;
                    int no_of_channels = mVolumes.size();
                    if (streamOutPrimary->isStreamOutPrimary() || streamOutPrimary->isStreamOutMedia()) {
                        /* Get mute status and volumes from PRIMARY_PLAYBACK or MEDIA_PLAYBACK */
                        mMuted = streamOutPrimary->mMuted;
                        if (streamOutPrimary->isStreamVolumeProgrammed()) {
                            streamOutPrimary->getHwVolume(&Volumes);
                            for(iter_channel = 0; iter_channel < no_of_channels; iter_channel++) {
                                mVolumes[iter_channel] = Volumes[0];
                            }
                        }
                        auto portVolumes = streamOutPrimary->getPortVolumes();
                        if (!portVolumes.empty()) {
                            mPortVolumes.assign(no_of_channels, portVolumes[0]);
                        }
                        LOG(INFO) << __func__ << " Overriding Offload Volume";
                        break;
                    }
                } else {
                    LOG(ERROR) << __func__ << " Stream Obj NULL";
                }
                ++itr;
            }
        }
        ModulePrimary::outListMutex.unlock();
        applyVolume();
    }
    if (mTag == Usecase::HAPTICS_PLAYBACK) {

        hapticChannelLayout = AudioChannelLayout::make<AudioChannelLayout::Tag::layoutMask>
           (mMixPortConfig.channelMask.value().get<AudioChannelLayout::Tag::layoutMask>() & (AudioChannelLayout::LAYOUT_HAPTIC_AB));

        LOG(ERROR) << __func__ << mLogPrefix << " pal channel info for haptics stream "
               << hapticChannelLayout.toString();

        palHapticChannelInfo = PlatformConverter::getPalChannelInfoForChannelCount(
          getChannelCount(hapticChannelLayout));

        if (palHapticChannelInfo == nullptr) {
            LOG(ERROR) << __func__ << mLogPrefix << " failed to find pal channel info for haptics"
               << hapticChannelLayout.toString();
            return ;
        }
        mHapticsStreamAttributes.type = PAL_STREAM_HAPTICS;
        mHapticsStreamAttributes.flags = static_cast<pal_stream_flags_t>(0);
        mHapticsStreamAttributes.direction = PAL_AUDIO_OUTPUT;
        mHapticsStreamAttributes.out_media_config.sample_rate = Platform::kDefaultOutputSampleRate;
        mHapticsStreamAttributes.out_media_config.bit_width = Platform::kDefaultPCMBidWidth;
        mHapticsStreamAttributes.out_media_config.aud_fmt_id = Platform::kDefaultPalPCMFormat;
        mHapticsStreamAttributes.out_media_config.ch_info = *(palHapticChannelInfo);
        mHapticsStreamAttributes.info.opt_stream_info.haptics_type = PAL_STREAM_HAPTICS_RINGTONE;

        mHapticsDevice.id = PAL_DEVICE_OUT_HAPTICS_DEVICE;
        mHapticsDevice.config.sample_rate = Platform::kDefaultOutputSampleRate;
        mHapticsDevice.config.bit_width = Platform::kDefaultPCMBidWidth;
        mHapticsDevice.config.ch_info = mHapticsStreamAttributes.out_media_config.ch_info;
        mHapticsDevice.config.aud_fmt_id = Platform::kDefaultPalPCMFormat;

        int32_t ret =
        ::pal_stream_open(&mHapticsStreamAttributes, 1, &mHapticsDevice, 0, nullptr,
                          palFn, cookie, &(this->mHapticsPalHandle));

        if (ret) {
                LOG(ERROR) << __func__ << mLogPrefix << " pal Haptics Stream Open Error ret:"
                << ret;
            }
    }

    const auto palOpenApiEndTime = std::chrono::steady_clock::now();

    if (karaoke) {
        int size = palDevices.size();
        mAudExt.mKarokeExtension->karaoke_open(palDevices[size - 1].id, palFn,
                                               attr.get()->out_media_config.ch_info);
    }
    auto bufConfig = getBufferConfig();
    if (mTag == Usecase::ULL_PLAYBACK) {
        //The buffer size for ULL_PLAYBACK set to PAL should not be more than 2ms
        const size_t durationMs = 1; // set to 1ms
        size_t frameSizeInBytes = getFrameSizeInBytes(
                mMixPortConfig.format.value(), mMixPortConfig.channelMask.value());
        bufConfig.bufferSize = durationMs *
                    (mMixPortConfig.sampleRate.value().value /1000) * frameSizeInBytes;
    }

    size_t ringBufSizeInBytes = bufConfig.bufferSize;

    if(attr->type == PAL_STREAM_LOW_LATENCY)
    {
        property_get("ro.boot.audio", audio_boot_prop, "");
        if (strcmp(audio_boot_prop, "ar") == 0) {
            ringBufSizeInBytes *= 2;
            LOG(DEBUG) << __func__ << mLogPrefix << "ringBufSizeInBytes doubled here from it's orignal value to " << ringBufSizeInBytes;
        }
    }

    const size_t ringBufCount = bufConfig.bufferCount;

    if (mTag == Usecase::HAPTICS_PLAYBACK && mHapticsPalHandle) {
        size_t hapticsFrameSize = getFrameSizeInBytes(mMixPortConfig.format.value(), channelLayout);
        ringBufSizeInBytes = LowLatencyPlayback::kPeriodSize * hapticsFrameSize;
    }

    if (auto converter = Platform::requiresBufferReformat(mMixPortConfig);
        converter && !mBufferFormatConverter.has_value()) {
        mBufferFormatConverter = std::make_unique<BufferFormatConverter>(
                converter->first, converter->second, ringBufSizeInBytes);
        LOG(DEBUG) << __func__ << mLogPrefix << "created format converter from format "
                   << converter->first << " to format " << converter->second;
    }

    auto palBufferConfig = mPlatform.getPalBufferConfig(ringBufSizeInBytes, ringBufCount);
    LOG(DEBUG) << __func__ << mLogPrefix << "set pal_stream_set_buffer_size to "
               << std::to_string(ringBufSizeInBytes) << " with count "
               << std::to_string(ringBufCount);
    if (int32_t ret =
                ::pal_stream_set_buffer_size(this->mPalHandle, nullptr, palBufferConfig.get());
        ret) {
        LOG(ERROR) << __func__ << mLogPrefix << " pal_stream_set_buffer_size failed!!! ret:" << ret;
        ::pal_stream_close(mPalHandle);
        mPalHandle = nullptr;
        return;
    }
    if (mTag == Usecase::HAPTICS_PLAYBACK && mHapticsPalHandle) {
        const size_t hapticsRingBufCount = ringBufCount;
        size_t hapticsFrameSize = getFrameSizeInBytes(mMixPortConfig.format.value(), hapticChannelLayout);
        const size_t hapticsRingBufSizeInBytes = LowLatencyPlayback::kPeriodSize * hapticsFrameSize;

        auto hapticsPalBufferConfig = mPlatform.getPalBufferConfig(hapticsRingBufSizeInBytes, hapticsRingBufCount);
        if (int32_t ret =
                 ::pal_stream_set_buffer_size(this->mHapticsPalHandle, nullptr, hapticsPalBufferConfig.get());
            ret) {
            LOG(ERROR) << __func__ << mLogPrefix << " pal_stream_set_buffer_size failed!!! ret:" << ret;
            ::pal_stream_close(mHapticsPalHandle);
            mHapticsPalHandle = nullptr;
            return;
        }
    }

    if (mTag == Usecase::COMPRESS_OFFLOAD_PLAYBACK) {
        // Must be before pal stream start
        std::get<CompressPlayback>(mExt).setAndConfigureCodecInfo(mPalHandle);
    }

    const auto palStartApiStartTime = std::chrono::steady_clock::now();
    if (int32_t ret = ::pal_stream_start(this->mPalHandle); ret) {
        LOG(ERROR) << __func__ << mLogPrefix << " pal_stream_start failed, ret:" << ret;
        ::pal_stream_close(mPalHandle);
        mPalHandle = nullptr;
        return;
        }

    if (mTag == Usecase::HAPTICS_PLAYBACK && mHapticsPalHandle) {
        if (int32_t ret = ::pal_stream_start(this->mHapticsPalHandle); ret) {
            LOG(ERROR) << __func__ << mLogPrefix << " failed to start haptics stream. ret:" << ret;
            ::pal_stream_close(mHapticsPalHandle);
            mHapticsPalHandle = nullptr;
            return;
        }
    }

    const auto palStartApiEndTime = std::chrono::steady_clock::now();

    if (karaoke) mAudExt.mKarokeExtension->karaoke_start();

    LOG(VERBOSE) << __func__ << mLogPrefix << " pal_stream_start successful";

    if (mPlaybackRate != sDefaultPlaybackRate) {
        LOG(DEBUG) << __func__ << mLogPrefix << ": using playspeed " << mPlaybackRate.speed;
        mPlatform.setPlaybackRate(mPalHandle, mTag, mPlaybackRate);
    }

    LOG(INFO) << __func__ << mLogPrefix << ": Volume for stream is " <<
      (mMuted ? "Muted" : "Unmuted");
    pal_stream_set_mute(mPalHandle, mMuted);

    LOG(INFO) << __func__ << mLogPrefix << ": stream is configured";
    enableOffloadEffects(true, attr->type);
    const auto endTime = std::chrono::steady_clock::now();
    using FloatMillis = std::chrono::duration<float, std::milli>;
    const float palStreamOpenTimeTaken =
            std::chrono::duration_cast<FloatMillis>(palOpenApiEndTime - palOpenApiStartTime)
                    .count();
    const float palStreamStartTimeTaken =
            std::chrono::duration_cast<FloatMillis>(palStartApiEndTime - palStartApiStartTime)
                    .count();
    const float timeTaken = std::chrono::duration_cast<FloatMillis>(endTime - startTime).count();
    LOG(INFO) << __func__ << mLogPrefix << ": completed in " << timeTaken
              << " ms [pal_stream_open: " << palStreamOpenTimeTaken
              << ", ms pal_stream_start: " << palStreamStartTimeTaken << " ms]";
}


void StreamOutPrimary::enableOffloadEffects(const bool enable,
            pal_stream_type_t palStreamType = PAL_STREAM_INVALID) {
    if (mTag == Usecase::COMPRESS_OFFLOAD_PLAYBACK || mTag == Usecase::PCM_OFFLOAD_PLAYBACK) {
        auto& ioHandle = mMixPortConfig.ext.get<AudioPortExt::Tag::mix>().handle;
        if (enable) {
            mHalEffects.startEffect(ioHandle, mPalHandle);
            LOG(VERBOSE) << __func__ << mLogPrefix;
        } else {
            mHalEffects.stopEffect(ioHandle);
        }
    }
}

ndk::ScopedAStatus StreamOutPrimary::getRecommendedLatencyModes(
        std::vector<::aidl::android::media::audio::common::AudioLatencyMode>* _aidl_return) {

     int ret = 0;

     if (!hasBluetoothA2dpDevice(mConnectedDevices)) {
         return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
     }

     ret = mPlatform.getRecommendedLatencyModes(_aidl_return);
     if (ret) ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
     return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus StreamOutPrimary::setLatencyMode(
            ::aidl::android::media::audio::common::AudioLatencyMode in_mode) {

    LOG(DEBUG) << __func__ << mLogPrefix << ": latency mode " << toString(in_mode);
    int ret = 0;

    if (!hasBluetoothA2dpDevice(mConnectedDevices)) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
    }

    ret = mPlatform.setLatencyMode((uint32_t)in_mode);
    if (ret) ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);

    return ndk::ScopedAStatus::ok();
}

void StreamOutPrimary::shutdown_I() {
    if (mTag == Usecase::COMPRESS_OFFLOAD_PLAYBACK) {
        std::get<CompressPlayback>(mExt).setAndConfigureCodecInfo(nullptr);
    } else if (mTag == Usecase::MMAP_PLAYBACK) {
        std::get<MMapPlayback>(mExt).setPalHandle(nullptr);
    }

    if (karaoke) mAudExt.mKarokeExtension->karaoke_stop();
    /*
     * Callers include the power policy callback and the destructor, neither of which
     * runs on this stream's worker thread and neither of which stops that worker
     * first. Block further writes and drain any in-flight one before closing, so the
     * worker cannot be left dereferencing a PAL stream that has been freed.
     */
    {
        std::unique_lock<std::mutex> guard(mWriteStateMutex);
        mClosing = true;
        if (!mWriteDoneCv.wait_for(guard, kWriteDrainTimeoutMs,
                                   [this]() { return !mWriteInFlight; })) {
            LOG(ERROR) << __func__ << mLogPrefix
                       << ": timed out draining in-flight write, closing anyway";
        }
    }
    mPalHandleMutex.lock();
    if (mPalHandle != nullptr) {
        enableOffloadEffects(false);
        abandonFocus();
        ::pal_stream_stop(mPalHandle);
        ::pal_stream_close(mPalHandle);
    }
    if (mHapticsPalHandle != nullptr) {
        ::pal_stream_stop(mHapticsPalHandle);
        ::pal_stream_close(mHapticsPalHandle);
        if (mHapticsBuffer) {
            mHapticsBuffer = nullptr;
        }
        mHapticsBufSize = 0;
    }

    mIsPaused = false;
    mPalHandle = nullptr;
    mPalHandleMutex.unlock();
    mHapticsPalHandle = nullptr;
    /* Cleared so a later burst can reconfigure and reuse this stream after standby. */
    {
        std::lock_guard<std::mutex> guard(mWriteStateMutex);
        mClosing = false;
    }
    LOG(VERBOSE) << __func__ << mLogPrefix;
}

::android::status_t StreamOutPrimary::getHwTimeStamp(::aidl::android::hardware::audio::core::StreamDescriptor::Reply* reply) {
    LOG(VERBOSE) << "Enter :" << __func__;
    if (!reply) {
        LOG(ERROR) << "Null in reply - " << "Failed to get hw timestamp";
        return ::android::INVALID_OPERATION;
    }
    // for stream out we use the system uptime as the time stamp
    reply->observable.timeNs = ::android::uptimeNanos();
    LOG(VERBOSE) << "android::uptimeNanos() -> TimeStamp - reply->observable.timeNs: " << reply->observable.timeNs;
    LOG(VERBOSE) << "Exit : " << __func__;
    return ::android::OK;
}

int64_t StreamOutPrimary::GetSourceLatency() {
    auto attr = mPlatform.getPalStreamAttributes(mMixPortConfig, false);
    switch (attr->type) {
        case PAL_STREAM_DEEP_BUFFER:
            return DEEP_BUFFER_PLATFORM_CAPTURE_DELAY;
        case PAL_STREAM_LOW_LATENCY:
            return LOW_LATENCY_PLATFORM_CAPTURE_DELAY;
        case PAL_STREAM_VOIP_TX:
            return VOIP_TX_PLATFORM_CAPTURE_DELAY;
        case PAL_STREAM_RAW:
            return RAW_STREAM_PLATFORM_CAPTURE_DELAY;
            // TODO: Add more streamtypes if available in pal
        default:
            return 0;
    }
}

int64_t StreamOutPrimary::GetRenderLatency(std::string address) {
    auto streamAttributes_ = mPlatform.getPalStreamAttributes(mMixPortConfig, false);
    int ret = -EINVAL;
    long long latency = 0;
    if (mPalHandle) {
        ret = pal_stream_get_rendering_latency(mPalHandle, &latency);
        LOG(VERBOSE) << "ret " << ret << ", latency " << latency;
        return latency;
    }
    switch (streamAttributes_->type) {
        case PAL_STREAM_DEEP_BUFFER:
        case PAL_STREAM_PLAYBACK_BUS:
            if (((address.compare("BUS03_PHONE")) == 0) ||
                ((address.compare("BUS01_SYS_NOTIFICATION")) == 0) ||
                ((address.compare("BUS02_NAV_GUIDANCE")) == 0) ||
                ((address.compare("BUS05_ALERTS")) == 0)){
                return LOW_LATENCY_PLATFORM_DELAY;
            } else {
                return DEEP_BUFFER_PLATFORM_DELAY;
            }
        case PAL_STREAM_LOW_LATENCY:
            return LOW_LATENCY_PLATFORM_DELAY;
        case PAL_STREAM_COMPRESSED:
        case PAL_STREAM_PCM_OFFLOAD:
            return PCM_OFFLOAD_PLATFORM_DELAY;
        case PAL_STREAM_ULTRA_LOW_LATENCY:
            return ULL_PLATFORM_DELAY;
        // TODO: Add more usecases/type as in current hal, once they are available in pal
        default:
            return 0;
    }
}
::android::status_t StreamOutPrimary::burstZero() {
    LOG(VERBOSE) << __func__ << mLogPrefix;
    if (mTag == Usecase::MMAP_PLAYBACK) {
        return startMMAP();
    }
    return ::android::OK;
}

::android::status_t StreamOutPrimary::startMMAP() {
    auto& mmap = std::get<MMapPlayback>(mExt);
    if (auto ret = mmap.start(); ret) {
        LOG(ERROR) << __func__ << mLogPrefix << ": failed";
        return ret;
    }
    return ::android::OK;
}

::android::status_t StreamOutPrimary::stopMMAP() {
    auto& mmap = std::get<MMapPlayback>(mExt);
    if (auto ret = mmap.stop(); ret) {
        LOG(ERROR) << __func__ << mLogPrefix << ": failed";
        return ret;
    }
    return ::android::OK;
}

} // namespace qti::audio::core
