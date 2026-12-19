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

#include "visage/app.h"

#include <catch2/catch_test_macros.hpp>

#import <Cocoa/Cocoa.h>

using namespace visage;

namespace {
  class CountingFrame : public Frame {
  public:
    void draw(Canvas& canvas) override {
      draws++;
      canvas.setColor(0xff00ff00);
      canvas.fill(0, 0, width(), height());
    }

    int draws = 0;
  };

  void pumpRunLoop(double seconds) {
    [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
  }
}

TEST_CASE("macOS overlay windows leave input to the view beneath and draw only when called",
          "[integration]") {
  NSWindow* host = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 200, 160)
                                               styleMask:NSWindowStyleMaskTitled
                                                 backing:NSBackingStoreBuffered
                                                   defer:NO];
  host.releasedWhenClosed = NO;
  NSView* parent = host.contentView;
  [host orderFront:nil];

  {
    CountingFrame frame;
    ApplicationWindow overlay;
    overlay.setWindowDimensions(Dimension::nativePixels(120), Dimension::nativePixels(100));
    overlay.addChild(&frame);
    frame.setBounds(overlay.localBounds());
    overlay.showOverlay((__bridge void*)parent);

    REQUIRE(overlay.window());
    REQUIRE(overlay.window()->isOverlay());
    NSView* view = (__bridge NSView*)overlay.window()->nativeHandle();
    REQUIRE(view.superview == parent);
    REQUIRE_FALSE(view.acceptsFirstResponder);
    REQUIRE(host.firstResponder != view);
    REQUIRE([view hitTest:NSMakePoint(10, 10)] == nil);
    REQUIRE([parent hitTest:NSMakePoint(10, 10)] == parent);
    REQUIRE(view.trackingAreas.count == 0);
    REQUIRE(view.registeredDraggedTypes.count == 0);

    pumpRunLoop(0.05);
    int drawn = frame.draws;
    frame.redraw();
    pumpRunLoop(0.2);
    REQUIRE(frame.draws == drawn);

    overlay.window()->drawCallback(1.0);
    REQUIRE(frame.draws == drawn + 1);

    overlay.removeChild(&frame);
  }

  [host close];
}
