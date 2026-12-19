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

#include "visage_graphics/canvas.h"
#include "visage_graphics/image.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <memory>
#include <random>

using namespace visage;
using namespace Catch;

static std::vector<unsigned char> solidTga(int width, int height, unsigned int argb) {
  std::vector<unsigned char> tga(18, 0);
  tga[2] = 2;
  tga[12] = width;
  tga[13] = width >> 8;
  tga[14] = height;
  tga[15] = height >> 8;
  tga[16] = 32;
  tga[17] = 0x28;
  for (int i = 0; i < width * height; ++i) {
    tga.push_back(argb);
    tga.push_back(argb >> 8);
    tga.push_back(argb >> 16);
    tga.push_back(argb >> 24);
  }
  return tga;
}

static void requireTransparentEdges(const Screenshot& screenshot, int x, int y, int size) {
  for (int i = 2; i < size - 2; ++i) {
    REQUIRE(screenshot.sample(x + size, y + i).hexRed() == 0);
    REQUIRE(screenshot.sample(x + i, y + size).hexRed() == 0);
  }
}

TEST_CASE("Data atlas grows only as tall as its data needs for wide rows", "[graphics]") {
  ImageAtlas atlas(ImageAtlas::DataType::Float32);
  std::vector<float> wide(2048 * 3, 0.5f);
  std::vector<float> small(16, 0.25f);
  ImageAtlas::PackedImage wide_data = atlas.addData((const unsigned char*)wide.data(), 2048, 3);
  ImageAtlas::PackedImage small_data1 = atlas.addData((const unsigned char*)small.data(), 16);
  ImageAtlas::PackedImage small_data2 = atlas.addData((const unsigned char*)small.data() + 4, 12);

  REQUIRE(atlas.width() == 4096);
  REQUIRE(atlas.height() == 64);
}

TEST_CASE("Image atlas repack leaves no old pixels around images", "[graphics]") {
  std::vector<unsigned char> red = solidTga(40, 40, 0xffff0000);
  std::vector<unsigned char> blue = solidTga(10, 10, 0xff0000ff);
  std::vector<unsigned char> green = solidTga(30, 30, 0xff00ff00);

  Canvas canvas;
  canvas.setWindowless(128, 128);
  canvas.setColor(0xff000000);
  canvas.fill(0, 0, canvas.width(), canvas.height());
  canvas.setColor(0xffffffff);
  canvas.image(red.data(), red.size(), 0, 0, 40, 40);
  canvas.image(blue.data(), blue.size(), 60, 0, 10, 10);
  canvas.submit();

  canvas.clearDrawnShapes();
  canvas.setColor(0xff000000);
  canvas.fill(0, 0, canvas.width(), canvas.height());
  canvas.setColor(0xffffffff);
  canvas.image(blue.data(), blue.size(), 100, 0, 10, 10);
  canvas.image(green.data(), green.size(), 40.75f, 40.75f, 30, 30);
  canvas.submit();

  requireTransparentEdges(canvas.takeScreenshot(), 40, 40, 30);
}

TEST_CASE("Image atlas ignores leftover GPU memory", "[graphics]") {
  std::vector<unsigned char> red = solidTga(63, 63, 0xffff0000);
  std::vector<unsigned char> blue = solidTga(10, 10, 0xff0000ff);
  std::vector<unsigned char> green = solidTga(30, 30, 0xff00ff00);
  Canvas canvas;
  {
    Canvas previous;
    previous.setWindowless(128, 128);
    previous.setColor(0xffffffff);
    previous.image(red.data(), red.size(), 0, 0, 63, 63);
    previous.submit();
    previous.takeScreenshot();
  }

  canvas.setWindowless(128, 128);
  canvas.setColor(0xff000000);
  canvas.fill(0, 0, canvas.width(), canvas.height());
  canvas.setColor(0xffffffff);
  canvas.image(green.data(), green.size(), 40.75f, 40.75f, 30, 30);
  canvas.image(blue.data(), blue.size(), 100, 0, 10, 10);
  canvas.submit();

  requireTransparentEdges(canvas.takeScreenshot(), 40, 40, 30);
}

TEST_CASE("Canvas skips images without image data", "[graphics]") {
  static const unsigned char kNoData[] = { 0 };
  std::vector<unsigned char> empty;
  Canvas canvas;
  canvas.setWindowless(30, 10);
  canvas.setColor(0xff000000);
  canvas.fill(0, 0, 30, 10);
  canvas.setColor(0xffffffff);
  canvas.image(nullptr, 0, 0, 0, 10, 10);
  canvas.image(empty.data(), static_cast<int>(empty.size()), 10, 0, 10, 10);
  canvas.image(kNoData, 0, 20, 0, 10, 10);

  const Screenshot& screenshot = canvas.takeScreenshot();
  REQUIRE(screenshot.sample(5, 5).hexRed() == 0);
  REQUIRE(screenshot.sample(15, 5).hexRed() == 0);
  REQUIRE(screenshot.sample(25, 5).hexRed() == 0);
}

TEST_CASE("Canvas draws raw images and uploads a new revision again", "[graphics]") {
  std::vector<unsigned char> texels(4 * 4 * 4);
  auto fill = [&](unsigned char red, unsigned char blue) {
    for (int i = 0; i < 4 * 4; ++i) {
      texels[i * 4] = red;
      texels[i * 4 + 1] = 0;
      texels[i * 4 + 2] = blue;
      texels[i * 4 + 3] = 0xff;
    }
  };

  Image image(texels.data(), static_cast<int>(texels.size()), 4, 4);
  image.raw = true;

  auto draw = [&](Canvas& canvas) {
    canvas.clearDrawnShapes();
    canvas.setColor(0xff000000);
    canvas.fill(0, 0, canvas.width(), canvas.height());
    canvas.setColor(0xffffffff);
    canvas.image(image, 2, 2);
    canvas.image(image, 10, 0, 20, 10);
    return canvas.takeScreenshot();
  };

  Canvas canvas;
  canvas.setWindowless(30, 10);
  fill(0xff, 0);
  const Screenshot& red = draw(canvas);
  REQUIRE(red.sample(3, 3).hexRed() == 0xff);
  REQUIRE(red.sample(3, 3).hexBlue() == 0);
  REQUIRE(red.sample(7, 7).hexRed() == 0);
  REQUIRE(red.sample(20, 5).hexRed() == 0xff);

  fill(0, 0xff);
  image.revision = 1;
  const Screenshot& blue = draw(canvas);
  REQUIRE(blue.sample(3, 3).hexBlue() == 0xff);
  REQUIRE(blue.sample(3, 3).hexRed() == 0);
  REQUIRE(blue.sample(20, 5).hexBlue() == 0xff);
}

TEST_CASE("Canvas filters a stretched image's edges without darkening them", "[graphics]") {
  static const unsigned char kTexels[] = { 0xff, 0, 0, 0xff, 0, 0, 0, 0 };

  auto draw = [](bool premultiplied) {
    Image image(kTexels, sizeof(kTexels), 2, 1);
    image.raw = true;
    image.premultiplied = premultiplied;
    Canvas canvas;
    canvas.setWindowless(80, 20);
    canvas.setColor(0xff000000);
    canvas.fill(0, 0, 80, 20);
    canvas.setColor(0xffffffff);
    canvas.image(image, 0, 0, 80, 20);
    return canvas.takeScreenshot();
  };

  for (bool premultiplied : { false, true }) {
    INFO("premultiplied " << premultiplied);
    const Screenshot& screenshot = draw(premultiplied);
    REQUIRE(screenshot.sample(20, 10).hexRed() >= 0xf0);
    REQUIRE(screenshot.sample(60, 10).hexRed() <= 0x10);
    unsigned int middle = screenshot.sample(40, 10).hexRed();
    REQUIRE(middle >= 0x70);
    REQUIRE(middle <= 0x90);
  }
}

TEST_CASE("Canvas cuts a clamped stretched image without squeezing it", "[graphics]") {
  static const unsigned char kTexels[] = { 255, 0, 0,   255, 0,   255, 0,   255,
                                           0,   0, 255, 255, 255, 255, 255, 255 };
  Image image(kTexels, sizeof(kTexels), 4, 1);
  image.raw = true;

  auto draw = [&](float clamp_left, float clamp_right) {
    Canvas canvas;
    canvas.setWindowless(100, 40);
    canvas.setColor(0xff000000);
    canvas.fill(0, 0, canvas.width(), canvas.height());
    canvas.setClampBounds(clamp_left, 0, clamp_right - clamp_left, 40);
    canvas.setColor(0xffffffff);
    canvas.image(image, 0, 0, 80, 20);
    return canvas.takeScreenshot();
  };

  SECTION("Cut on the left") {
    const Screenshot& cut = draw(50, 100);
    const Color white = cut.sample(70, 10);
    REQUIRE(white.hexRed() > 0xc0);
    REQUIRE(white.hexGreen() > 0xc0);
    REQUIRE(white.hexBlue() > 0xc0);
    const Color blue = cut.sample(52, 10);
    REQUIRE(blue.hexRed() < 0x40);
    REQUIRE(blue.hexBlue() > 0xc0);
  }

  SECTION("Cut on the right") {
    const Screenshot& cut = draw(0, 30);
    const Color red = cut.sample(10, 10);
    REQUIRE(red.hexRed() > 0xc0);
    REQUIRE(red.hexGreen() < 0x40);
    const Color green = cut.sample(27, 10);
    REQUIRE(green.hexGreen() > 0xc0);
    REQUIRE(green.hexRed() < 0x40);
  }
}

TEST_CASE("Regions draw untinted images and white shapes until a color is set", "[graphics]") {
  static constexpr int kSize = 20;
  std::vector<unsigned char> magenta = solidTga(kSize, kSize, 0xffff00ff);

  Canvas canvas;
  canvas.setWindowless(3 * kSize, kSize);
  Region colored;
  Region image;
  Region shape;
  canvas.addRegion(&colored);
  canvas.addRegion(&image);
  canvas.addRegion(&shape);
  colored.setBounds(0, 0, kSize, kSize);
  image.setBounds(kSize, 0, kSize, kSize);
  shape.setBounds(2 * kSize, 0, kSize, kSize);

  for (int frame = 0; frame < 3; ++frame) {
    canvas.beginRegion(&colored);
    canvas.setColor(0xff00ff00);
    canvas.fill(0, 0, kSize, kSize);
    canvas.endRegion();

    canvas.beginRegion(&image);
    canvas.image(magenta.data(), magenta.size(), 0, 0, kSize, kSize);
    canvas.endRegion();

    canvas.beginRegion(&shape);
    canvas.fill(0, 0, kSize, kSize);
    canvas.endRegion();

    const Screenshot& screenshot = canvas.takeScreenshot();
    INFO("frame " << frame);
    Color image_pixel = screenshot.sample(kSize + kSize / 2, kSize / 2);
    REQUIRE(image_pixel.hexRed() == 0xff);
    REQUIRE(image_pixel.hexGreen() == 0);
    REQUIRE(image_pixel.hexBlue() == 0xff);
    Color shape_pixel = screenshot.sample(2 * kSize + kSize / 2, kSize / 2);
    REQUIRE(shape_pixel.hexRed() == 0xff);
    REQUIRE(shape_pixel.hexGreen() == 0xff);
    REQUIRE(shape_pixel.hexBlue() == 0xff);
  }
}

TEST_CASE("Image atlas shrinks once most of its images are no longer drawn", "[graphics]") {
  std::vector<unsigned char> texels(256 * 256 * 4, 0x80);
  ImageAtlas atlas(ImageAtlas::DataType::RGBA8);
  std::vector<ImageAtlas::PackedImage> drawn;
  for (int i = 0; i < 80; ++i) {
    Image image(texels.data(), static_cast<int>(texels.size()), 256, 256);
    image.raw = true;
    image.revision = i;
    drawn.push_back(atlas.addImage(image));
  }
  long long grown = static_cast<long long>(atlas.width()) * atlas.height();
  REQUIRE(grown >= 80LL * 256 * 256);

  drawn.erase(drawn.begin() + 2, drawn.end());
  atlas.clearStaleImages();
  long long kept = static_cast<long long>(atlas.width()) * atlas.height();
  REQUIRE(kept * 4 <= grown);
  REQUIRE(kept >= 2LL * 256 * 256);
}

TEST_CASE("Canvas draws the images left after the image atlas shrinks", "[graphics]") {
  static constexpr int kSize = 256;
  std::vector<std::vector<unsigned char>> texels;
  for (int i = 0; i < 40; ++i)
    texels.emplace_back(kSize * kSize * 4, static_cast<unsigned char>(i == 0 ? 0xff : 0x10));

  auto raw = [&](int i) {
    Image image(texels[i].data(), static_cast<int>(texels[i].size()), kSize, kSize);
    image.raw = true;
    return image;
  };

  Canvas canvas;
  canvas.setWindowless(kSize, kSize);
  canvas.setColor(0xffffffff);
  for (int i = 0; i < 40; ++i)
    canvas.image(raw(i), 0, 0);
  canvas.submit();
  long long grown = static_cast<long long>(canvas.imageAtlas()->width()) * canvas.imageAtlas()->height();

  canvas.clearDrawnShapes();
  canvas.setColor(0xffffffff);
  canvas.image(raw(0), 0, 0);
  const Screenshot& screenshot = canvas.takeScreenshot();
  long long kept = static_cast<long long>(canvas.imageAtlas()->width()) * canvas.imageAtlas()->height();
  REQUIRE(kept * 4 <= grown);
  REQUIRE(screenshot.sample(kSize / 2, kSize / 2).hexRed() == 0xff);
}
