#ifndef VIDEO_DECODER_XGEN_H
#define VIDEO_DECODER_XGEN_H

#include <memory>
#include <atomic>
#include <fstream>
#include <iostream>
#include <memory>
#include <glm.hpp>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <exception>
extern "C" {
    #define HAVE_STDINT_H 1
    #include <nestegg/nestegg.h>
    #include <vpx/vpx_decoder.h>
    #include <vpx/vp8dx.h>
}


using namespace std;
using namespace glm;


enum class WebMDecodeStatus{
    FILE_READING = 0,
    READY = 1,
    WAIT_DECODE = 2,
    DECODING = 3,
    DECODED = 4,
    DECODE_ERROR = 5
};

enum WebMCodecType{
    VP8 = 0,
    VP9 = 1
};

class WebMVideoDecoder {
public:
    WebMVideoDecoder(const std::string& filePath);
    ~WebMVideoDecoder();
    // getters and setters
    WebMDecodeStatus getStatus() const;
    vec2 getVideoSize() const;           // фактический размер
    vec2 getVideoDisplaySize() const;    // размер, в котором нужно рисовать
    // methods
    float getFrameDuration();
    void copyDataToTexture(uint textureid);
    void decodeNewFrame();          // декодирование
    void decodeNewFrameAsync();
    bool isLastFrameDecoded();      // декодировали ли мы только что последний кадр видео?
    
private:
    // meta
    std::atomic<WebMDecodeStatus> _status;
    std::string _filePath;
    // file data
    std::shared_ptr<std::ifstream> _stream;
    // Container + codec
    nestegg* _nesteg;
    uint64 _videoDuration;
    uint64 _timeStampScale;
    uint _tracksCount;
    nestegg_video_params _nestegVideoParams;
    int _videoCodecId;
    WebMCodecType _videoCodecType;
    double _decodedFrameDurationSec;
    uint64 _defaultFrameDurationNanoSec;
    double _defaultFrameDurationSec;
    double _curFrameDurationSec;
    bool _withAlpha;
    vpx_codec_iface_t* _vpxInterface;
    vpx_codec_ctx_t _normalCodec;
    vpx_codec_ctx_t _alphaCodec;
    u8* _decodedBuffer;
    uint _bufferStride;
    size_t _decodedBufferSize;
    float _deltaSumm;
    std::atomic<bool> _isLastFrameDecoded;
    // Синхронизация задания на декодирование и безопасного доступа к буферу кадра.
    std::mutex _decodeMutex;
    std::condition_variable _decodeCondition;
    std::thread _decodeThread;
    bool _decodeRequested; // Поток должен начать декодирование следующего кадра.
    bool _decodeBusy;      // Декодер занят; готовый буфер пока нельзя копировать в текстуру.
    bool _decodeStop;      // Запрос корректно завершить фоновый поток.
    std::exception_ptr _decodeException; // Ошибка фонового потока передаётся основному.
    
private:
    void setStatus(WebMDecodeStatus newStatus);
    int loadDataStream();
    int initializeWebMContainer();
    int initializeCodec();
    void decodeThreadLoop();
};

typedef shared_ptr<WebMVideoDecoder> WebMVideoDecoderPtr;


#endif // VIDEO_SPRITE_XGEN_H
