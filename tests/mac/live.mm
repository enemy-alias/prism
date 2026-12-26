// The unit in its own process, as Logic runs it: sound playing, window open, then a photograph of the screen.
#import <Cocoa/Cocoa.h>
#import <AudioToolbox/AudioToolbox.h>
#import <CoreAudioKit/CoreAudioKit.h>
#include <atomic>
#include <thread>
#include <vector>
static void spin (double s) { NSDate* e = [NSDate dateWithTimeIntervalSinceNow: s]; while ([e timeIntervalSinceNow] > 0) @autoreleasepool { NSEvent* ev = [NSApp nextEventMatchingMask: NSEventMaskAny untilDate: [NSDate dateWithTimeIntervalSinceNow: 0.01] inMode: NSDefaultRunLoopMode dequeue: YES]; if (ev) [NSApp sendEvent: ev]; } }
int main (int argc, char** argv)
{
    @autoreleasepool
    {
        setvbuf (stdout, nullptr, _IONBF, 0); [NSApplication sharedApplication]; [NSApp setActivationPolicy: NSApplicationActivationPolicyRegular]; AudioComponentDescription d { 'aumu', 'Prsm', 'Intm', 0, 0 }; __block AUAudioUnit* au = nil; [AUAudioUnit instantiateWithComponentDescription: d options: kAudioComponentInstantiation_LoadOutOfProcess completionHandler: ^(AUAudioUnit* a, NSError* e) { au = a; if (e) printf ("error %s\n", e.description.UTF8String); }]; for (int i = 0; i < 200 && ! au; ++i) spin (0.05); if (! au) return 1;
        NSError* er = nil; au.maximumFramesToRender = 512; [au allocateRenderResourcesAndReturnError: &er]; printf ("unit %s, render error %s\n", au.componentVersion ? "ready" : "?", er ? er.description.UTF8String : "none"); std::atomic<bool> run { true }; std::atomic<float> peak { 0 }; AURenderBlock rb = au.renderBlock; AUScheduleMIDIEventBlock mb = au.scheduleMIDIEventBlock; const double sr = au.outputBusses[0].format.sampleRate;
        std::thread t ([&] { std::vector<float> l (512), r (512); double at = 0; int k = 0; while (run) { if (mb && k % 60 == 0) { const uint8_t on[3] = { 0x90, (uint8_t) (48 + k / 60 % 5), 100 }; mb (AUEventSampleTimeImmediate, 0, 3, on); } struct { AudioBufferList b; AudioBuffer x; } a; a.b.mNumberBuffers = 2; a.b.mBuffers[0] = { 1, 2048, l.data() }; a.b.mBuffers[1] = { 1, 2048, r.data() }; AudioUnitRenderActionFlags f = 0; AudioTimeStamp ts {}; ts.mFlags = kAudioTimeStampSampleTimeValid; ts.mSampleTime = at; rb (&f, &ts, 512, 0, &a.b, nil); at += 512; ++k; for (float v : l) if (std::fabs (v) > peak) peak = std::fabs (v); std::this_thread::sleep_for (std::chrono::microseconds ((int) (512 / sr * 1e6 * 0.9))); } });
        spin (1); __block NSViewController* vc = nil; __block bool done = false; NSDate* t0 = [NSDate date]; [au requestViewControllerWithCompletionHandler: ^(AUViewControllerBase* x) { vc = x; done = true; }]; for (int i = 0; i < 400 && ! done; ++i) spin (0.05); printf ("window ready after %.2f s: %d, %.0f x %.0f, peak %.2f\n", -[t0 timeIntervalSinceNow], vc != nil, vc.preferredContentSize.width, vc.preferredContentSize.height, peak.load());
        if (vc) { NSWindow* w = [NSWindow windowWithContentViewController: vc]; w.releasedWhenClosed = NO; [w setFrameOrigin: NSMakePoint (0, 0)]; [w makeKeyAndOrderFront: nil]; [NSApp activateIgnoringOtherApps: YES]; spin (5); std::string c = std::string ("screencapture -x ") + argv[1] + ".png; ps -Ao pid,%cpu,command | grep -iE 'AUHosting' | grep -v grep | cut -c1-120"; system (c.c_str()); spin (0.5); [w close]; } run = false; t.join(); printf ("done\n"); _Exit (0);
    }
}
