/* Copyright Vital Audio, LLC
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL
 * THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
 * DEALINGS IN THE SOFTWARE.
 */

#include "texture.h"

#include <cstring>
#include <set>

namespace visage {
  static std::set<Texture*>& liveTextures() {
    static std::set<Texture*> textures;
    return textures;
  }

  static gpu::TextureFormat gpuFormat(Texture::Format format) {
    switch (format) {
    case Texture::Format::RGBA8: return gpu::TextureFormat::RGBA8;
    case Texture::Format::RGBA16F: return gpu::TextureFormat::RGBA16F;
    case Texture::Format::RGBA32F: return gpu::TextureFormat::RGBA32F;
    }
    return gpu::TextureFormat::RGBA8;
  }

  void Texture::releaseAll() {
    for (Texture* texture : liveTextures())
      texture->release();
  }

  Texture::Texture(int width, int height, Format format) :
      width_(width), height_(height), format_(format) {
    liveTextures().insert(this);
  }

  Texture::~Texture() {
    release();
    liveTextures().erase(this);
  }

  int Texture::bytesPerTexel() const {
    switch (format_) {
    case Format::RGBA8: return 4;
    case Format::RGBA16F: return 8;
    case Format::RGBA32F: return 16;
    }
    return 4;
  }

  void Texture::setData(const void* data, bool keep) {
    const uint8_t* bytes = static_cast<const uint8_t*>(data);
    data_.assign(bytes, bytes + static_cast<size_t>(width_) * height_ * bytesPerTexel());
    keep_ = keep;
    stale_ = true;
  }

  bool Texture::hasContents() const {
    return !data_.empty() ||
           (uploaded_ && gpu::isValid(handle_) && generation_ == gpu::contentsGeneration());
  }

  gpu::TextureHandle Texture::handle() {
    if (gpu::isValid(handle_) && generation_ != gpu::contentsGeneration()) {
      uploaded_ = false;
      stale_ = !data_.empty();
    }
    generation_ = gpu::contentsGeneration();

    if (!gpu::isValid(handle_)) {
      handle_ = gpu::createTexture2D(width_, height_, gpuFormat(format_));
      uploaded_ = false;
      stale_ = !data_.empty();
      if (!stale_ && gpu::isValid(handle_)) {
        std::vector<uint8_t> clear(static_cast<size_t>(width_) * height_ * bytesPerTexel(), 0);
        gpu::updateTexture2D(handle_, 0, 0, width_, height_,
                             gpu::copy(clear.data(), static_cast<uint32_t>(clear.size())));
      }
    }

    if (stale_ && gpu::isValid(handle_)) {
      gpu::updateTexture2D(handle_, 0, 0, width_, height_,
                           gpu::copy(data_.data(), static_cast<uint32_t>(data_.size())));
      stale_ = false;
      uploaded_ = true;
      if (!keep_) {
        data_.clear();
        data_.shrink_to_fit();
      }
    }
    return handle_;
  }

  void Texture::release() {
    if (gpu::isValid(handle_) && gpu::initialized())
      gpu::destroy(handle_);
    handle_ = {};
    uploaded_ = false;
  }
}
