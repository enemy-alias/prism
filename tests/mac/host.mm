// Opens PRISM the way a host does: finds the Audio Unit, asks for its window, puts it on screen, and photographs it.
#import <Cocoa/Cocoa.h>
#import <AudioToolbox/AudioToolbox.h>
#import <AudioUnit/AUCocoaUIView.h>
#import <CoreAudioKit/CoreAudioKit.h>
#include <cstdio>
#include <string>
static void spin (double s) { NSDate* e = [NSDate dateWithTimeIntervalSinceNow: s]; while ([e timeIntervalSinceNow] > 0) { @autoreleasepool { NSEvent* ev = [NSApp nextEventMatchingMask: NSEventMaskAny untilDate: [NSDate dateWithTimeIntervalSinceNow: 0.01] inMode: NSDefaultRunLoopMode dequeue: YES]; if (ev) [NSApp sendEvent: ev]; } } }
static int fails = 0;
static void picture (NSView* v, NSString* path) { NSBitmapImageRep* r = [v bitmapImageRepForCachingDisplayInRect: v.bounds]; if (! r) { printf ("  no picture\n"); return; } [v cacheDisplayInRect: v.bounds toBitmapImageRep: r]; [[r representationUsingType: NSBitmapImageFileTypePNG properties: @{}] writeToFile: path atomically: YES]; int n = 0; NSMutableSet* c = [NSMutableSet set]; for (int y = 0; y < r.pixelsHigh; y += 23) for (int x = 0; x < r.pixelsWide; x += 23) { [c addObject: [[r colorAtX: x y: y] description]]; ++n; } printf ("  picture %ld x %ld, %lu colours in %d samples\n", (long) r.pixelsWide, (long) r.pixelsHigh, (unsigned long) c.count, n); if (c.count < 20) { ++fails; printf ("  FAIL: the window is empty\n"); } }
int main (int argc, char** argv)
{
    @autoreleasepool
    {
        setvbuf (stdout, nullptr, _IONBF, 0); [NSApplication sharedApplication]; [NSApp setActivationPolicy: NSApplicationActivationPolicyRegular]; NSString* out = argc > 1 ? @(argv[1]) : @".";
        AudioComponentDescription d { 'aumu', 'Prsm', 'Intm', 0, 0 }; AudioComponent c = AudioComponentFindNext (nullptr, &d); if (! c) { printf ("FAIL: not found\n"); return 1; } UInt32 ver = 0; AudioComponentGetVersion (c, &ver); printf ("found, version %u.%u.%u\n", ver >> 16, (ver >> 8) & 255, ver & 255);
        for (int round = 0; round < 3; ++round)
        {
            printf ("in process, opening %d\n", round + 1); AudioUnit u = nullptr; OSStatus e = AudioComponentInstanceNew (c, &u); printf ("  instance %d\n", (int) e); if (e) { ++fails; break; } AudioUnitInitialize (u); if (argc > 2 && round == 0) { printf ("  update the file while the unit runs: %d\n", system (argv[2])); spin (1); } AudioUnitCocoaViewInfo info {}; UInt32 sz = sizeof info; e = AudioUnitGetProperty (u, kAudioUnitProperty_CocoaUI, kAudioUnitScope_Global, 0, &info, &sz); printf ("  view info %d\n", (int) e); { NSError* le = nil; NSBundle* bb = [NSBundle bundleWithURL: (__bridge NSURL*) info.mCocoaAUViewBundleLocation]; const bool ok = [bb loadAndReturnError: &le]; printf ("  bundle loads: %d %s\n", ok, le ? le.description.UTF8String : ""); }
            NSBundle* b = [NSBundle bundleWithURL: (__bridge NSURL*) info.mCocoaAUViewBundleLocation]; printf ("  bundle %s class %s\n", b.bundlePath.UTF8String, ((__bridge NSString*) info.mCocoaAUViewClass[0]).UTF8String); Class k = [b classNamed: (__bridge NSString*) info.mCocoaAUViewClass[0]]; if (! k) { k = NSClassFromString ((__bridge NSString*) info.mCocoaAUViewClass[0]); printf ("  class only by name: %d\n", k != nil); } id<AUCocoaUIBase> f = [[k alloc] init]; NSView* v = [f uiViewForAudioUnit: u withSize: NSMakeSize (400, 300)];
            printf ("  view %.0f x %.0f\n", v.frame.size.width, v.frame.size.height); if (v.frame.size.height < 400) { ++fails; printf ("  FAIL: wrong size\n"); } NSWindow* w = [[NSWindow alloc] initWithContentRect: NSMakeRect (40, 40, v.frame.size.width, v.frame.size.height) styleMask: NSWindowStyleMaskTitled backing: NSBackingStoreBuffered defer: NO]; w.releasedWhenClosed = NO; [w.contentView addSubview: v]; [w makeKeyAndOrderFront: nil]; spin (2.5); printf ("  after 2.5 s: view %.0f x %.0f\n", v.frame.size.width, v.frame.size.height); picture (v, [NSString stringWithFormat: @"%@/host_%d.png", out, round + 1]); [v removeFromSuperview]; [w close]; v = nil; spin (0.3); AudioUnitUninitialize (u); AudioComponentInstanceDispose (u); spin (0.2);
        }
        for (int oop = 0; oop < 2; ++oop)
        {
            printf ("%s, as an AUAudioUnit\n", oop ? "out of process" : "in process"); __block AUAudioUnit* au = nil; __block bool done = false; [AUAudioUnit instantiateWithComponentDescription: d options: oop ? kAudioComponentInstantiation_LoadOutOfProcess : kAudioComponentInstantiation_LoadInProcess completionHandler: ^(AUAudioUnit* a, NSError* er) { au = a; if (er) printf ("  error %s\n", er.description.UTF8String); done = true; }]; for (int i = 0; i < 400 && ! done; ++i) spin (0.05); if (! au) { printf ("  no unit\n"); if (! oop) ++fails; continue; } NSError* er = nil; [au allocateRenderResourcesAndReturnError: &er];
            __block NSViewController* vc = nil; done = false; [au requestViewControllerWithCompletionHandler: ^(AUViewControllerBase* x) { vc = x; done = true; }]; for (int i = 0; i < 400 && ! done; ++i) spin (0.05); printf ("  controller %d\n", vc != nil); if (! vc) { if (! oop) ++fails; continue; } NSView* v = vc.view; printf ("  view %.0f x %.0f preferred %.0f x %.0f\n", v.frame.size.width, v.frame.size.height, vc.preferredContentSize.width, vc.preferredContentSize.height); NSWindow* w = [NSWindow windowWithContentViewController: vc]; w.releasedWhenClosed = NO; [w makeKeyAndOrderFront: nil]; spin (3); printf ("  after 3 s: view %.0f x %.0f\n", v.frame.size.width, v.frame.size.height); picture (v, [NSString stringWithFormat: @"%@/host_au%d.png", out, oop]); [w close]; spin (0.3);
        }
        printf (fails ? "%d FAILED\n" : "host checks passed\n", fails);
    }
    return fails ? 1 : 0;
}
