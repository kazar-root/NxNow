#pragma once

// iPhone and iPad: VideoToolbox pictures drawn by OpenGL without a copy.
// Apple's headers stay in the .cpp: they clash with Borealis's names.

#if defined(PLATFORM_IOS)

namespace nxnow::ios
{

// False once a picture could not be shared: decoding then copies pictures
// to memory again, as before.
bool ZeroCopyEnabled();

// Whether this VideoToolbox picture (a CVPixelBufferRef) can be shared:
// 8-bit 4:2:0 in two planes, in GPU-shared memory.
bool IsSharablePicture(void* pixel_buffer);

// Both planes of the current picture as OpenGL textures (interface thread).
class PictureTextures
{
  public:
    PictureTextures() = default;
    ~PictureTextures();
    PictureTextures(const PictureTextures&) = delete;
    PictureTextures& operator=(const PictureTextures&) = delete;

    // Replaces the textures with this picture's. False when it cannot be
    // shared (ZeroCopyEnabled() turns false).
    bool Wrap(void* pixel_buffer);
    // OpenGL texture names: 0 the brightness, 1 the colour (two channels).
    unsigned Plane(int index) const;

  private:
    void ReleasePlanes();

    void* cache_ = nullptr;
    void* planes_[2] = {nullptr, nullptr};
};

} // namespace nxnow::ios

#endif
