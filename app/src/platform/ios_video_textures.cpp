#if defined(PLATFORM_IOS)

#include "ios_video_textures.hpp"

#include <CoreVideo/CoreVideo.h>
#include <OpenGLES/ES3/gl.h>
#include <objc/message.h>
#include <objc/runtime.h>

#include <atomic>

// CVOpenGLESTextureCache is deprecated with OpenGL ES, which NxNow draws with.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

namespace nxnow::ios
{
namespace
{
std::atomic<bool> g_zero_copy {true};

// [EAGLContext currentContext], from C++.
void* CurrentContext()
{
    Class context_class = objc_getClass("EAGLContext");
    if (!context_class)
        return nullptr;
    using CurrentContextFunction = id (*)(Class, SEL);
    return reinterpret_cast<CurrentContextFunction>(objc_msgSend)(
        context_class, sel_registerName("currentContext"));
}
} // namespace

bool ZeroCopyEnabled()
{
    return g_zero_copy.load(std::memory_order_relaxed);
}

bool IsSharablePicture(void* pixel_buffer)
{
    if (!pixel_buffer)
        return false;
    auto* buffer = static_cast<CVPixelBufferRef>(pixel_buffer);
    const OSType format = CVPixelBufferGetPixelFormatType(buffer);
    return (format == kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange ||
            format == kCVPixelFormatType_420YpCbCr8BiPlanarFullRange) &&
           CVPixelBufferGetPlaneCount(buffer) == 2 && CVPixelBufferGetIOSurface(buffer) != nullptr;
}

PictureTextures::~PictureTextures()
{
    ReleasePlanes();
    if (cache_)
        CFRelease(static_cast<CVOpenGLESTextureCacheRef>(cache_));
}

void PictureTextures::ReleasePlanes()
{
    for (auto& plane : planes_) {
        if (plane)
            CFRelease(static_cast<CVOpenGLESTextureRef>(plane));
        plane = nullptr;
    }
}

bool PictureTextures::Wrap(void* pixel_buffer)
{
    if (!g_zero_copy.load(std::memory_order_relaxed) || !IsSharablePicture(pixel_buffer))
        return false;
    if (!cache_) {
        void* context = CurrentContext();
        CVOpenGLESTextureCacheRef cache = nullptr;
        if (!context ||
            CVOpenGLESTextureCacheCreate(kCFAllocatorDefault, nullptr, context, nullptr, &cache) !=
                kCVReturnSuccess) {
            g_zero_copy.store(false, std::memory_order_relaxed);
            return false;
        }
        cache_ = cache;
    }

    auto* buffer = static_cast<CVPixelBufferRef>(pixel_buffer);
    auto* cache = static_cast<CVOpenGLESTextureCacheRef>(cache_);
    CVOpenGLESTextureRef planes[2] = {nullptr, nullptr};
    for (int index = 0; index < 2; ++index) {
        const GLsizei width = static_cast<GLsizei>(CVPixelBufferGetWidthOfPlane(buffer, index));
        const GLsizei height = static_cast<GLsizei>(CVPixelBufferGetHeightOfPlane(buffer, index));
        const CVReturn result = CVOpenGLESTextureCacheCreateTextureFromImage(
            kCFAllocatorDefault, cache, buffer, nullptr, GL_TEXTURE_2D,
            index == 0 ? GL_R8 : GL_RG8, width, height, index == 0 ? GL_RED : GL_RG,
            GL_UNSIGNED_BYTE, static_cast<size_t>(index), &planes[index]);
        if (result != kCVReturnSuccess || !planes[index]) {
            for (auto* plane : planes)
                if (plane)
                    CFRelease(plane);
            g_zero_copy.store(false, std::memory_order_relaxed);
            return false;
        }
    }

    // The textures shown last time go; the cache recycles them.
    ReleasePlanes();
    for (int index = 0; index < 2; ++index) {
        planes_[index] = planes[index];
        glBindTexture(CVOpenGLESTextureGetTarget(planes[index]), CVOpenGLESTextureGetName(planes[index]));
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    CVOpenGLESTextureCacheFlush(cache, 0);
    return true;
}

unsigned PictureTextures::Plane(int index) const
{
    if (index < 0 || index > 1 || !planes_[index])
        return 0;
    return CVOpenGLESTextureGetName(static_cast<CVOpenGLESTextureRef>(planes_[index]));
}

} // namespace nxnow::ios

#pragma clang diagnostic pop

#endif
