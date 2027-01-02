// UIKit side of the iOS platform: window, OpenGL ES layer, touches, gamepad, life cycle.
// UIKit keeps the main thread; the game runs its ordinary blocking loop on another one.
#import <GameController/GameController.h>
#import <OpenGLES/ES3/gl.h>
#import <QuartzCore/QuartzCore.h>
#import <UIKit/UIKit.h>
#include <pthread.h>
#include <stdatomic.h>

#include "ios_app.h"

#if __has_feature(objc_arc) == 0
#error "ios_app.m needs -fobjc-arc"
#endif

#define MAX_FINGERS 10
#define MAX_BUTTONS 32

typedef struct {
  const void* key;  // UITouch, compared only
  int id;
  float x, y;
  bool used, ended, seen;  // a touch shorter than a frame is still reported once
} Finger;

// Everything below is shared by the two threads and protected by `lock`.
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed = PTHREAD_COND_INITIALIZER;
static Finger fingers[MAX_FINGERS];
static int nextFinger = 1;
static bool active = false, parked = false, resized = false, started = false;
static unsigned long refresh = 0;
static float safe[4], scale = 1;

static int argCount;
static char** argValues;

// Game thread only.
GLuint iosScreenFramebuffer = 0;
static GLuint screenColour = 0;
static EAGLContext* context;
static CAEAGLLayer* layer;

// ------------------------------------------------------------------ game thread
static void attachLayer(int* width, int* height) {
  GLint w = 0, h = 0;
  glBindRenderbuffer(GL_RENDERBUFFER, screenColour);
  [context renderbufferStorage:GL_RENDERBUFFER fromDrawable:layer];
  glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_WIDTH, &w);
  glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_HEIGHT, &h);
  if (w > 0 && h > 0) *width = w, *height = h;
}

bool iosCreateScreen(int* width, int* height) {
  context = [[EAGLContext alloc] initWithAPI:kEAGLRenderingAPIOpenGLES3];
  if (!context || ![EAGLContext setCurrentContext:context]) return false;
  glGenFramebuffers(1, &iosScreenFramebuffer);
  glGenRenderbuffers(1, &screenColour);
  glBindFramebuffer(GL_FRAMEBUFFER, iosScreenFramebuffer);
  attachLayer(width, height);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, screenColour);
  return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}

void iosDestroyScreen(void) {
  glDeleteRenderbuffers(1, &screenColour);
  glDeleteFramebuffers(1, &iosScreenFramebuffer);
  [EAGLContext setCurrentContext:nil];
  context = nil;
}

bool iosPresent(bool vsync, int* width, int* height) {
  glBindRenderbuffer(GL_RENDERBUFFER, screenColour);
  [context presentRenderbuffer:GL_RENDERBUFFER];

  bool interrupted = false;
  pthread_mutex_lock(&lock);
  unsigned long last = refresh;
  while (!active || (vsync && refresh == last)) {
    if (!active && !parked) {
      pthread_mutex_unlock(&lock);
      glFinish();
      pthread_mutex_lock(&lock);
      if (active) continue;
      interrupted = parked = true;
      pthread_cond_broadcast(&changed);
    }
    pthread_cond_wait(&changed, &lock);
    if (active) parked = false;
  }
  parked = false;
  bool resize = resized;
  resized = false;
  pthread_mutex_unlock(&lock);

  if (resize) attachLayer(width, height);
  glBindFramebuffer(GL_FRAMEBUFFER, iosScreenFramebuffer);
  return interrupted;
}

int iosReadTouches(IosTouch* out, int max) {
  int n = 0;
  pthread_mutex_lock(&lock);
  for (int i = 0; i < MAX_FINGERS; i++) {
    Finger* f = &fingers[i];
    if (f->used && f->ended && f->seen) f->used = false;
    if (!f->used || n == max) continue;
    f->seen = true;
    out[n++] = (IosTouch){f->id, f->x, f->y};
  }
  pthread_mutex_unlock(&lock);
  return n;
}

bool iosReadGamepad(char* b, int buttonCount, float* a, int axisCount) {
  @autoreleasepool {
    GCExtendedGamepad* pad = nil;
    for (GCController* c in GCController.controllers)
      if ((pad = c.extendedGamepad)) break;
    memset(b, 0, (size_t)buttonCount);
    memset(a, 0, sizeof(float) * (size_t)axisCount);
    if (!pad) return false;
    b[1] = pad.dpad.up.pressed;
    b[2] = pad.dpad.right.pressed;
    b[3] = pad.dpad.down.pressed;
    b[4] = pad.dpad.left.pressed;
    b[5] = pad.buttonY.pressed;
    b[6] = pad.buttonB.pressed;
    b[7] = pad.buttonA.pressed;
    b[8] = pad.buttonX.pressed;
    b[9] = pad.leftShoulder.pressed;
    b[10] = pad.leftTrigger.pressed;
    b[11] = pad.rightShoulder.pressed;
    b[12] = pad.rightTrigger.pressed;
    b[13] = pad.buttonOptions.pressed;
    b[15] = pad.buttonMenu.pressed;
    b[16] = pad.leftThumbstickButton.pressed;
    b[17] = pad.rightThumbstickButton.pressed;
    a[0] = pad.leftThumbstick.xAxis.value;
    a[1] = -pad.leftThumbstick.yAxis.value;
    a[2] = pad.rightThumbstick.xAxis.value;
    a[3] = -pad.rightThumbstick.yAxis.value;
    a[4] = pad.leftTrigger.value * 2 - 1;
    a[5] = pad.rightTrigger.value * 2 - 1;
    return true;
  }
}

float iosPixelScale(void) {
  pthread_mutex_lock(&lock);
  float s = scale;
  pthread_mutex_unlock(&lock);
  return s;
}

void iosSafeArea(float out[4]) {
  pthread_mutex_lock(&lock);
  memcpy(out, safe, sizeof safe);
  pthread_mutex_unlock(&lock);
}

static void* gameThread(void* unused) {
  (void)unused;
  pthread_setname_np("game");
  int code;
  @autoreleasepool {
    code = engineMain(argCount, argValues);
  }
  exit(code);
}

// ------------------------------------------------------------------ main thread
static void setActive(bool on) {
  pthread_mutex_lock(&lock);
  active = on;
  if (!on)  // the system cancels touches anyway
    for (int i = 0; i < MAX_FINGERS; i++) fingers[i].ended = true;
  pthread_cond_broadcast(&changed);
  pthread_mutex_unlock(&lock);
}

// OpenGL calls in the background get the process killed: wait for the game to stop.
static void waitUntilParked(void) {
  struct timespec limit;
  clock_gettime(CLOCK_REALTIME, &limit);
  limit.tv_sec += 3;
  pthread_mutex_lock(&lock);
  while (started && !parked && !active)
    if (pthread_cond_timedwait(&changed, &lock, &limit) != 0) break;
  pthread_mutex_unlock(&lock);
}

@interface GameView : UIView
@end

@implementation GameView
+ (Class)layerClass {
  return CAEAGLLayer.class;
}

- (instancetype)initWithFrame:(CGRect)frame {
  if ((self = [super initWithFrame:frame])) {
    self.multipleTouchEnabled = YES;
    self.opaque = YES;
    self.backgroundColor = UIColor.blackColor;
    CAEAGLLayer* l = (CAEAGLLayer*)self.layer;
    l.opaque = YES;
    l.drawableProperties = @{kEAGLDrawablePropertyRetainedBacking : @NO, kEAGLDrawablePropertyColorFormat : kEAGLColorFormatRGBA8};
  }
  return self;
}

- (void)layoutSubviews {
  [super layoutSubviews];
  UIScreen* screen = self.window.windowScene.screen;
  if (!screen || self.bounds.size.width < 1) return;
  CGFloat s = screen.nativeScale;
  self.contentScaleFactor = s;
  layer = (CAEAGLLayer*)self.layer;
  UIEdgeInsets in = self.safeAreaInsets;
  pthread_mutex_lock(&lock);
  scale = (float)s;
  safe[0] = (float)(in.left * s);
  safe[1] = (float)(in.top * s);
  safe[2] = (float)(in.right * s);
  safe[3] = (float)(in.bottom * s);
  resized = true;
  bool first = !started;
  started = true;
  pthread_mutex_unlock(&lock);
  if (!first) return;
  pthread_attr_t attr;
  pthread_t thread;
  pthread_attr_init(&attr);
  pthread_attr_setstacksize(&attr, 8 << 20);  // like a desktop main thread
  pthread_attr_set_qos_class_np(&attr, QOS_CLASS_USER_INTERACTIVE, 0);
  pthread_create(&thread, &attr, gameThread, NULL);
  pthread_attr_destroy(&attr);
}

- (void)safeAreaInsetsDidChange {
  [super safeAreaInsetsDidChange];
  [self setNeedsLayout];
}

- (void)track:(NSSet<UITouch*>*)touches ended:(BOOL)ended {
  pthread_mutex_lock(&lock);
  for (UITouch* t in touches) {
    const void* key = (__bridge const void*)t;
    Finger* f = NULL;
    for (int i = 0; i < MAX_FINGERS && !f; i++)
      if (fingers[i].used && !fingers[i].ended && fingers[i].key == key) f = &fingers[i];
    if (!f && !ended)
      for (int i = 0; i < MAX_FINGERS && !f; i++)
        if (!fingers[i].used) {
          f = &fingers[i];
          *f = (Finger){.key = key, .id = nextFinger++, .used = true};
        }
    if (!f) continue;
    CGPoint p = [t locationInView:self];
    f->x = (float)p.x * scale;
    f->y = (float)p.y * scale;
    f->ended = ended;
  }
  pthread_mutex_unlock(&lock);
}
- (void)touchesBegan:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
  [self track:touches ended:NO];
}
- (void)touchesMoved:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
  [self track:touches ended:NO];
}
- (void)touchesEnded:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
  [self track:touches ended:YES];
}
- (void)touchesCancelled:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
  [self track:touches ended:YES];
}
@end

@interface GameViewController : UIViewController
@end

@implementation GameViewController {
  CADisplayLink* _link;
}
- (void)loadView {
  self.view = [[GameView alloc] initWithFrame:CGRectZero];
}
- (void)viewDidLoad {
  [super viewDidLoad];
  _link = [CADisplayLink displayLinkWithTarget:self selector:@selector(tick)];
  _link.preferredFramesPerSecond = 60;
  [_link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
}
- (void)tick {
  pthread_mutex_lock(&lock);
  refresh++;
  pthread_cond_broadcast(&changed);
  pthread_mutex_unlock(&lock);
}
- (UIInterfaceOrientationMask)supportedInterfaceOrientations {
  return UIInterfaceOrientationMaskLandscape;
}
- (BOOL)prefersStatusBarHidden {
  return YES;
}
// Thumbs rest near the edges: the system gestures need a second swipe.
- (UIRectEdge)preferredScreenEdgesDeferringSystemGestures {
  return UIRectEdgeAll;
}
@end

@interface SceneDelegate : UIResponder <UIWindowSceneDelegate>
@property(nonatomic, strong) UIWindow* window;
@end

@implementation SceneDelegate
- (void)scene:(UIScene*)scene willConnectToSession:(UISceneSession*)session options:(UISceneConnectionOptions*)options {
  if (![scene isKindOfClass:UIWindowScene.class]) return;
  self.window = [[UIWindow alloc] initWithWindowScene:(UIWindowScene*)scene];
  self.window.rootViewController = [GameViewController new];
  [self.window makeKeyAndVisible];
}
- (void)sceneDidBecomeActive:(UIScene*)scene {
  UIApplication.sharedApplication.idleTimerDisabled = YES;
  iosAudioResume();
  setActive(true);
}
- (void)sceneWillResignActive:(UIScene*)scene {
  setActive(false);
}
- (void)sceneDidEnterBackground:(UIScene*)scene {
  waitUntilParked();
  iosAudioSuspend();
}
@end

@interface AppDelegate : UIResponder <UIApplicationDelegate>
@end

@implementation AppDelegate
- (UISceneConfiguration*)application:(UIApplication*)application
    configurationForConnectingSceneSession:(UISceneSession*)session
                                   options:(UISceneConnectionOptions*)options {
  UISceneConfiguration* c = [[UISceneConfiguration alloc] initWithName:nil sessionRole:session.role];
  c.delegateClass = SceneDelegate.class;
  return c;
}
@end

int main(int argc, char* argv[]) {
  argCount = argc;
  argValues = argv;
  @autoreleasepool {
    return UIApplicationMain(argc, argv, nil, NSStringFromClass(AppDelegate.class));
  }
}
