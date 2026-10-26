/*
 * Copyright (c) Qualcomm Technologies, Inc. and/or its subsidiaries.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#pragma once

#include <chrono>
#include <condition_variable>

#include <qti-audio-core/AudioUsecase.h>
#include <qti-audio-core/HalOffloadEffects.h>
#include <qti-audio-core/Stream.h>
#include <qti-audio-core/PlatformStreamCallback.h>
#include <aidl/android/media/audio/common/AudioOutputFlags.h>

#define LOW_LATENCY_PLATFORM_DELAY (13*1000LL)
#define DEEP_BUFFER_PLATFORM_DELAY (70*1000LL)
#define PCM_OFFLOAD_PLATFORM_DELAY (30*1000LL)
#define MMAP_PLATFORM_DELAY        (3*1000LL)
#define ULL_PLATFORM_DELAY         (4*1000LL)

namespace qti::audio::core {

class StreamOutPrimary : public StreamOut, public StreamCommonImpl, public PlatformStreamCallback {
  public:
    friend class ndk::SharedRefBase;
    StreamOutPrimary(StreamContext&& context,
                     const ::aidl::android::hardware::audio::common::SourceMetadata& sourceMetadata,
                     const std::optional<::aidl::android::media::audio::common::AudioOffloadInfo>&
                             offloadInfo, std::vector<AudioDevice> AudioDevices);
    StreamOutPrimary(StreamContext&& context,
                        const ::aidl::android::hardware::audio::common::SourceMetadata& sourceMetadata,
                        const std::optional<::aidl::android::media::audio::common::AudioOffloadInfo>&
                                offloadInfo, std::vector<AudioDevice> AudioDevices, AudioExtension& audExt, const Usecase tag,
                                        HalOffloadEffects& halEffects);

    virtual ~StreamOutPrimary() override;
    void initParams();
    int32_t setAggregateSourceMetadata(bool voiceActive) override;
    std::string getAddress() { return busAddr; };
    std::string setAddress(std::string Address);

    // Methods of 'DriverInterface'.
    ::android::status_t init() override;
    ::android::status_t drain(
            ::aidl::android::hardware::audio::core::StreamDescriptor::DrainMode) override;
    ::android::status_t flush() override; /* seek = pause + resume */
    ::android::status_t pause() override;
    ::android::status_t standby() override;
    ::android::status_t start() override;
    ::android::status_t transfer(void* buffer, size_t frameCount, size_t* actualFrameCount,
                                 int32_t* latencyMs) override;
    ::android::status_t refinePosition(
            ::aidl::android::hardware::audio::core::StreamDescriptor::Reply*
            /*reply*/) override;
    void shutdown() override;
    ::android::status_t getHwTimeStamp(::aidl::android::hardware::audio::core::StreamDescriptor::Reply*);
    // methods of StreamCommonInterface
    void updatePalDeviceForBusAddr(struct pal_device* devices, uint32_t numDevices,
        std::string busAddressString);
    ndk::ScopedAStatus getVendorParameters(
            const std::vector<std::string>& in_ids,
            std::vector<::aidl::android::hardware::audio::core::VendorParameter>* _aidl_return)
            override;
    ndk::ScopedAStatus setVendorParameters(
            const std::vector<::aidl::android::hardware::audio::core::VendorParameter>&
                    in_parameters,
            bool in_async) override;
    ndk::ScopedAStatus addEffect(
            const std::shared_ptr<::aidl::android::hardware::audio::effect::IEffect>& in_effect)
            override;
    ndk::ScopedAStatus removeEffect(
            const std::shared_ptr<::aidl::android::hardware::audio::effect::IEffect>& in_effect)
            override;

    ndk::ScopedAStatus updateMetadataCommon(const Metadata& metadata) override;

    // Methods of IStreamOut
    ndk::ScopedAStatus updateOffloadMetadata(
            const ::aidl::android::hardware::audio::common::AudioOffloadMetadata&
                    in_offloadMetadata) override;

    ndk::ScopedAStatus getHwVolume(std::vector<float>* _aidl_return) override;
    ndk::ScopedAStatus setHwVolume(const std::vector<float>& in_channelVolumes) override;

    ndk::ScopedAStatus setPortVolume(const std::vector<float>& in_channelVolumes);
    std::vector<float> getPortVolumes() const { return mPortVolumes; }

    bool isStreamVolumeProgrammed() const { return mStreamVolumeProgrammed; }

    ndk::ScopedAStatus getPlaybackRateParameters(
            ::aidl::android::media::audio::common::AudioPlaybackRate* _aidl_return) override;
    ndk::ScopedAStatus setPlaybackRateParameters(
            const ::aidl::android::media::audio::common::AudioPlaybackRate& in_playbackRate)
            override;
    // Methods called IModule
    ndk::ScopedAStatus setConnectedDevices(
            const std::vector<::aidl::android::media::audio::common::AudioDevice>& devices)
            override;
    ndk::ScopedAStatus reconfigureConnectedDevices() override;
    ndk::ScopedAStatus configureMMapStream(int32_t* fd, int64_t* burstSizeFrames, int32_t* flags,
                                           int32_t* bufferSizeFrames) override;

    void onClose() override { defaultOnClose(); }
    ndk::ScopedAStatus setLatencyMode(
                           ::aidl::android::media::audio::common::AudioLatencyMode in_mode) override;
    ndk::ScopedAStatus getRecommendedLatencyModes(
        std::vector<::aidl::android::media::audio::common::AudioLatencyMode>* _aidl_return) override;

    bool isStreamOutPrimary() { return (mTag == Usecase::PRIMARY_PLAYBACK) ? true : false; }
    bool isStreamOutMedia() { return (mTag == Usecase::MEDIA_PLAYBACK) ? true : false; }
    static std::mutex sourceMetadata_mutex_;

    // Methods from PlatformStreamCallback
    void onTransferReady() override;
    void onDrainReady() override;
    void onError() override;
    std::vector<::aidl::android::media::audio::common::AudioDevice> mAudioDevices; /* AudioDevices for Effects */
    uint64_t mBytesWritten; /* total bytes written, not cleared when entering standby */
    virtual void requestFocus() {};
    virtual void abandonFocus() {};
    bool mMuted = false;
    std::vector <::aidl::android::media::audio::common::AudioDevice>& getAudioDevice() {
        return mAudioDevices;
    }
    /* returns IoHandle needed by effects context */
    int getIoHandle() {
        return ioHandle_l;
    }
    /* returns outFlags for effects context */
    int32_t getOutFlags() {
        return outFlags;
    }
    /* return mPalHandle */
    pal_stream_handle_t* getPalHandle() {
        return mPalHandle;
   }
  protected:
    /*
     * opens, configures and starts pal stream, also validates the pal handle.
     */
    void configure();
    void resume();
    void shutdown_I();
    /* burst zero indicates that burst command with zero bytes issued from framework */
    ::android::status_t burstZero();
    ::android::status_t startMMAP();
    ::android::status_t stopMMAP();
    size_t getPlatformDelay() const noexcept;
    ::android::status_t onWriteError(const size_t sleepFrameCount);

    // This API calls startEffect/stopEffect only on offload/pcm offload outputs.
    virtual void enableOffloadEffects(const bool enable,
        pal_stream_type_t palStreamType);
    int64_t GetRenderLatency(std::string address);
    // API which are *_I are internal
    ndk::ScopedAStatus configureConnectedDevices_I();

    const Usecase mTag;
    const std::string mTagName;
    const size_t mFrameSizeBytes;
    bool mIsPaused{false};
    std::vector<float> mVolumes{};
    /* set by setHwVolume(); see isStreamVolumeProgrammed() */
    bool mStreamVolumeProgrammed = false;
    /* automotive bus port gain, applied on top of mVolumes; unity when unset */
    std::vector<float> mPortVolumes{};
    bool mUseCachedVolume = false;
    bool mHwVolumeSupported = false;
    bool mHwFlushSupported = false;
    bool mHwPauseSupported = false;
    // check validaty of mPalHandle before use
    pal_stream_handle_t* mPalHandle{nullptr};
    pal_stream_handle_t* mHapticsPalHandle{nullptr};
    static constexpr ::aidl::android::media::audio::common::AudioPlaybackRate sDefaultPlaybackRate =
            {.speed = 1.0f,
             .pitch = 1.0f,
             .fallbackMode = ::aidl::android::media::audio::common::AudioPlaybackRate::
                     TimestretchFallbackMode::FAIL};

    ::aidl::android::media::audio::common::AudioPlaybackRate mPlaybackRate;

    //Haptics Usecase
    struct pal_stream_attributes mHapticsStreamAttributes;
    struct pal_device mHapticsDevice;
    std::unique_ptr<uint8_t[]> mHapticsBuffer{nullptr};
    size_t mHapticsBufSize{0};
    ::android::status_t convertBufferAndWrite(const void* buffer, size_t frameCount);
    // This API splits and writes audio and haptics streams
    ::android::status_t hapticsWrite(const void *buffer, size_t frameCount);

    std::variant<std::monostate, PrimaryPlayback, DeepBufferPlayback, CompressPlayback,
                 PcmOffloadPlayback, VoipPlayback, SpatialPlayback, MMapPlayback, UllPlayback,
                 InCallMusic, HapticsPlayback,SysNotificationPlayback, NavGuidancePlayback,
                 PhonePlayback, AlertPlayback, MirrorPlayback,MediaPlayback, LowLatencyPlayback,
                 FrontPassengerPlayback, RearSeatPlayback>
            mExt;
    // references
    Platform& mPlatform{Platform::getInstance()};
    const ::aidl::android::media::audio::common::AudioPortConfig& mMixPortConfig;
    HalOffloadEffects& mHalEffects;
    AudioExtension& mAudExt;
    int64_t GetSourceLatency();
  private:
    int32_t outFlags;
    std::mutex mPalHandleMutex;   /* mutex for palhandle */
    /*
     * shutdown_I() can run on a foreign thread (power policy callback, destructor)
     * while the worker thread is inside pal_stream_write(). These track an in-flight
     * write so the closing thread waits for it, instead of freeing the PAL stream
     * under the worker. The write itself is deliberately not serialised.
     */
    std::mutex mWriteStateMutex;
    std::condition_variable mWriteDoneCv;
    bool mWriteInFlight = false;
    bool mClosing = false;
    static constexpr std::chrono::milliseconds kWriteDrainTimeoutMs{500};
    std::string mLogPrefix = "";
    bool isHwVolumeSupported();
    ndk::ScopedAStatus applyVolume();
    bool isHwFlushSupported();
    bool isHwPauseSupported();
    struct BufferConfig getBufferConfig();
    std::string busAddr = "";
    int ioHandle_l;
    // optional buffer format converter, if stream input and output formats are different
    std::optional<std::unique_ptr<BufferFormatConverter>> mBufferFormatConverter;
};

} // namespace qti::audio::core
