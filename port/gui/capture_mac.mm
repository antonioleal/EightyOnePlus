/* EightyOne+ - a picture of one of the program's windows (Cocoa).
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include "capture.h"

#include <wx/window.h>
#include <wx/string.h>
#import <Cocoa/Cocoa.h>

// AppKit draws the window's content view (controls and all) into a bitmap:
// a program may always draw its own windows, while a screen grab would
// need the Screen Recording permission.
bool CaptureWindow(wxWindow* window, const wxString& pngPath)
{
        if (!window || !window->IsShown()) return false;
        window->Update();
        @autoreleasepool
        {
                NSView* handle = (NSView*)window->GetHandle();
                NSWindow* nsWindow = [handle window];
                NSView* view = nsWindow ? [nsWindow contentView] : handle;
                if (!view) return false;
                NSRect bounds = [view bounds];
                if (bounds.size.width <= 0 || bounds.size.height <= 0) return false;
                NSBitmapImageRep* rep = [view bitmapImageRepForCachingDisplayInRect:bounds];
                if (!rep) return false;
                [view cacheDisplayInRect:bounds toBitmapImageRep:rep];

                // The window's background is drawn by its frame, not the
                // content view (labels are text on a clear background):
                // the window's colour first, the content on top.
                NSBitmapImageRep* out = [[[NSBitmapImageRep alloc]
                        initWithBitmapDataPlanes:NULL pixelsWide:[rep pixelsWide] pixelsHigh:[rep pixelsHigh]
                        bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO
                        colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0] autorelease];
                if (!out) return false;
                [out setSize:bounds.size];
                NSGraphicsContext* context = [NSGraphicsContext graphicsContextWithBitmapImageRep:out];
                [NSGraphicsContext saveGraphicsState];
                [NSGraphicsContext setCurrentContext:context];
                NSColor* background = nsWindow ? [nsWindow backgroundColor] : [NSColor windowBackgroundColor];
                // (A system colour follows the window's appearance, light or dark.)
                NSAppearance* appearance = nsWindow ? [nsWindow effectiveAppearance] : [NSApp effectiveAppearance];
                NSAppearance* previous = [NSAppearance currentAppearance];
                [NSAppearance setCurrentAppearance:appearance];
                [background setFill];
                NSRectFill(NSMakeRect(0, 0, bounds.size.width, bounds.size.height));
                [NSAppearance setCurrentAppearance:previous];
                [rep drawInRect:NSMakeRect(0, 0, bounds.size.width, bounds.size.height)
                       fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1.0
                 respectFlipped:YES hints:nil];
                [context flushGraphics];
                [NSGraphicsContext restoreGraphicsState];

                NSData* png = [out representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
                NSString* path = [NSString stringWithUTF8String:(const char*)pngPath.utf8_str()];
                return png && [png writeToFile:path atomically:YES];
        }
}
