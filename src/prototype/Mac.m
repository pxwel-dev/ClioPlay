#import <Cocoa/Cocoa.h>
#include <unistd.h>
extern void demo_init(int);
extern void demo_close(void);
extern void demo_key(int);
extern const uint16_t *demo_frame(void);
extern const char *demo_status(void);

@interface Console : NSObject<NSApplicationDelegate,NSWindowDelegate>
@property(strong) NSWindow *window;
@property(strong) NSImageView *screen;
@property(strong) NSBitmapImageRep *pixels;
@property(strong) NSTextField *status;
@property(strong) NSTimer *timer;
@property(strong) id keyboard;
@end
@implementation Console
-(void)paint {
 const uint16_t *src=demo_frame();
 unsigned char *dst=self.pixels.bitmapData;
 for(int i=0;i<480*272;i++){
  unsigned p=src[i];
  *dst++=(p>>11)*255/31;*dst++=((p>>5)&63)*255/63;*dst++=(p&31)*255/31;*dst++=255;
 }
 NSImage *image=[[NSImage alloc] initWithSize:NSMakeSize(480,272)];
 [image addRepresentation:self.pixels];
 self.screen.image=image;
 self.status.stringValue=[NSString stringWithUTF8String:demo_status()];
}
-(void)press:(NSButton*)sender {demo_key((int)sender.tag);[self paint];}
-(void)row:(NSArray*)names keys:(NSArray*)keys y:(int)y width:(int)width {
 CGFloat w=(width-6.0*(names.count-1))/names.count;
 for(int i=0;i<names.count;i++){
  NSButton *b=[NSButton buttonWithTitle:names[i] target:self action:@selector(press:)];
  b.tag=[keys[i] intValue];b.bezelStyle=NSBezelStyleRegularSquare;
  b.font=[NSFont systemFontOfSize:13 weight:NSFontWeightMedium];
  b.frame=NSMakeRect(16+i*(w+6),y,w,32);
  [self.window.contentView addSubview:b];
 }
}
-(void)applicationDidFinishLaunching:(NSNotification*)notification {
 NSString *resources=NSBundle.mainBundle.resourcePath;
 NSString *state=[NSBundle.mainBundle.bundlePath.stringByDeletingLastPathComponent stringByAppendingPathComponent:@"Simulator"];
 NSFileManager *fm=NSFileManager.defaultManager;
 NSString *car=[state stringByAppendingPathComponent:@"state/clio843"];
 [fm createDirectoryAtPath:car withIntermediateDirectories:YES attributes:nil error:nil];
 NSString *maps=[car stringByAppendingPathComponent:@"maps"];
 NSString *local=[resources stringByAppendingPathComponent:@"atlas-path.txt"];
 NSString *atlas=[[NSString stringWithContentsOfFile:local encoding:NSUTF8StringEncoding error:nil] stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
 if(atlas.length&&![fm fileExistsAtPath:maps])
  [fm createSymbolicLinkAtPath:maps withDestinationPath:atlas error:nil];
 BOOL fresh=![fm fileExistsAtPath:[car stringByAppendingPathComponent:@"prefs.ini"]];
 for(NSString *file in @[@"prefs.ini",@"font.bin"]){
  NSString *dest=[car stringByAppendingPathComponent:file];
  if(![fm fileExistsAtPath:dest])[fm copyItemAtPath:[resources stringByAppendingPathComponent:file] toPath:dest error:nil];
 }
 if(chdir(state.fileSystemRepresentation)||![fm fileExistsAtPath:@"state/clio843/font.bin"]){
  NSAlert *alert=[NSAlert new];alert.messageText=@"Cannot initialise the local simulator folder.";[alert runModal];[NSApp terminate:nil];return;
 }
 demo_init(fresh);
 int width=MIN(960,MIN(NSScreen.mainScreen.visibleFrame.size.width-64,(NSScreen.mainScreen.visibleFrame.size.height-224)*480/272));
 int height=width*272/480;
 self.window=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,width+32,height+177)
   styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
 self.window.title=@"ClioPlay 6.2   /   Driving simulator";
 self.window.delegate=self;self.window.releasedWhenClosed=NO;
 self.window.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
 self.window.backgroundColor=[NSColor colorWithSRGBRed:.065 green:.076 blue:.095 alpha:1];
 self.screen=[[NSImageView alloc] initWithFrame:NSMakeRect(16,161,width,height)];
 self.screen.imageScaling=NSImageScaleAxesIndependently;
 [self.window.contentView addSubview:self.screen];
 self.pixels=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:480 pixelsHigh:272 bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:480*4 bitsPerPixel:32];
 [self row:@[@"Widget ‹ (Q)",@"MENU",@"BACK",@"Dash (B)",@"Trips (N)",@"↑",@"↓",@"←",@"OK",@"→",@"Widget › (E)"] keys:@[@1,@68,@13,@315,@67,@103,@108,@105,@28,@106,@14] y:117 width:width];
 [self row:@[@"Layout",@"Sync (S)",@"Drive / end",@"Park / resume",@"Day / night",@"Notice",@"Camera",@"GPS on/off",@"Source (A)",@"BT on/off",@"Call"] keys:@[@305,@311,@301,@304,@300,@302,@307,@303,@310,@306,@308] y:76 width:width];
 self.status=[NSTextField labelWithString:@""];
 self.status.font=[NSFont monospacedDigitSystemFontOfSize:13 weight:NSFontWeightMedium];
 self.status.frame=NSMakeRect(19,41,width-6,22);[self.window.contentView addSubview:self.status];
 NSTextField *hint=[NSTextField labelWithString:@"Esc Split / Map   ·   Double Esc Dashboard   ·   B Dashboard / Split   ·   D Route   ·   F Continue unguided   ·   Q/E Widgets"];
 hint.textColor=NSColor.secondaryLabelColor;hint.frame=NSMakeRect(19,13,width-6,22);
 [self.window.contentView addSubview:hint];
 NSDictionary *keymap=@{@"b":@315,@"f":@316,@"v":@317,@"-":@313,@"=":@314,@"+":@314,@"t":@312,@"s":@311,@"m":@68,@"n":@67,@"c":@308,@"a":@310,@"w":@309,@"d":@301,@"q":@1,@"e":@14,@"[":@192,@"]":@191,@" ":@28};
 self.keyboard=[NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown handler:^NSEvent*(NSEvent*ev){
  if(ev.modifierFlags&NSEventModifierFlagCommand)return ev;
  NSNumber *key=@{@123:@105,@124:@106,@125:@108,@126:@103,@36:@28,@53:@13}[ @(ev.keyCode) ];
  if(!key&&ev.charactersIgnoringModifiers.length)key=keymap[ev.charactersIgnoringModifiers.lowercaseString];
  if(!key)return ev;
  if(!ev.isARepeat||key.intValue==103||key.intValue==108||key.intValue==313||key.intValue==314)demo_key(key.intValue);
  return nil;
 }];
 [self paint];[self.window center];[self.window makeKeyAndOrderFront:nil];[NSApp activateIgnoringOtherApps:YES];
 self.timer=[NSTimer scheduledTimerWithTimeInterval:1.0/60 repeats:YES block:^(NSTimer*t){[self paint];}];
}
-(BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)app{return YES;}
-(void)applicationWillTerminate:(NSNotification*)n{[self.timer invalidate];if(self.timer)demo_close();}
@end
int main(void){
 @autoreleasepool{
  NSApplication *app=[NSApplication sharedApplication];
  __attribute__((objc_precise_lifetime)) Console *delegate=[Console new];app.delegate=delegate;
  [app setActivationPolicy:NSApplicationActivationPolicyRegular];
  NSMenu *menu=[NSMenu new];NSMenuItem *item=[NSMenuItem new];[menu addItem:item];
  item.submenu=[NSMenu new];[item.submenu addItemWithTitle:@"Quit ClioPlay" action:@selector(terminate:) keyEquivalent:@"q"];app.mainMenu=menu;
  [app run];
 }
 return 0;
}
