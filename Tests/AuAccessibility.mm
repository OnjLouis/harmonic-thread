#import <AppKit/AppKit.h>
#import <AudioToolbox/AudioToolbox.h>
#import <AudioUnit/AUCocoaUIView.h>
#include <dlfcn.h>
#include <iostream>

static bool verifyEditor(NSArray* elements) {
    if (elements.count != 1) return false;
    id editor = elements.firstObject;
    if (![editor accessibilityTitle] || ![[editor accessibilityTitle] isEqualToString:@"Harmonic Thread"]
            || ![[editor accessibilityRole] isEqualToString:NSAccessibilityGroupRole])
        return false;

    bool preset = false, output = false, mode = false, help = false, page = false;
    for (id control in [editor accessibilityChildren]) {
        NSString* role = [control accessibilityRole];
        NSString* title = [control accessibilityTitle];
        if ([role isEqualToString:NSAccessibilityGroupRole]) return false;
        preset |= [role isEqualToString:NSAccessibilityPopUpButtonRole] && [title isEqualToString:@"Preset"];
        output |= [role isEqualToString:NSAccessibilitySliderRole] && [title isEqualToString:@"Output level"];
        page |= [role isEqualToString:NSAccessibilityPopUpButtonRole] && [title isEqualToString:@"Control page"];
        mode |= [role isEqualToString:NSAccessibilityPopUpButtonRole] && [title isEqualToString:@"Instrument mode"];
        help |= [role isEqualToString:NSAccessibilityButtonRole] && [title isEqualToString:@"Help"];
    }
    return preset && output && mode && page && help;
}

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
        auto* library = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
        if (library == nullptr) return 2;
        auto factory = reinterpret_cast<AudioComponentFactoryFunction>(dlsym(library, "Harmonic_ThreadAUFactory"));
        if (factory == nullptr) return 3;
        AudioComponentDescription desc {kAudioUnitType_MusicDevice, 'HtAx', 'OnjM', 0, 0};
        auto component = AudioComponentRegister(&desc, CFSTR("Harmonic Thread AX test"), 1, factory);
        AudioUnit unit {};
        if (component == nullptr || AudioComponentInstanceNew(component, &unit) != noErr) return 4;

        AudioUnitCocoaViewInfo info {};
        UInt32 bytes = sizeof(info);
        if (AudioUnitGetProperty(unit, kAudioUnitProperty_CocoaUI, kAudioUnitScope_Global, 0, &info, &bytes) != noErr)
            return 5;
        const auto viewClass = NSClassFromString((__bridge NSString*)info.mCocoaAUViewClass[0]);
        CFRelease(info.mCocoaAUViewClass[0]);
        CFRelease(info.mCocoaAUViewBundleLocation);
        id<AUCocoaUIBase> viewFactory = [[viewClass alloc] init];
        if (viewFactory == nil) return 6;

        NSWindow* host = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 1065, 510)
            styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:YES];
        bool passes = false;
        @autoreleasepool {
            NSView* view = [viewFactory uiViewForAudioUnit:unit withSize:NSMakeSize(1065, 510)];
            if (view == nil) return 7;
            [host.contentView addSubview:view];
            passes = verifyEditor(NSAccessibilityUnignoredChildren(host.contentView.subviews));
            [view removeFromSuperview];
        }
        AudioComponentInstanceDispose(unit);
        if (!passes) {
            std::cerr << "Expected one Harmonic Thread group with controls directly inside it\n";
            return 8;
        }
        std::cout << "One Harmonic Thread accessibility group with directly reachable controls\n";
    }
}
