// macOS Objective-C ARC WebView shim implementing the flat C23 bw_abi contract.
#import "bw_abi.h"
#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>
#import <objc/message.h>

@class BWWindow;

@protocol BWUNCenterClassProto <NSObject>
+ (id)currentNotificationCenter;
@end

@protocol BWUNCenterProto <NSObject>
- (void)requestAuthorizationWithOptions:(NSUInteger)options completionHandler:(void (^)(BOOL granted, NSError *error))completionHandler;
- (void)addNotificationRequest:(id)request withCompletionHandler:(void (^)(NSError *error))completionHandler;
@end

@protocol BWUNContentProto <NSObject>
- (void)setTitle:(NSString *)title;
- (void)setBody:(NSString *)body;
@end

@protocol BWUNRequestClassProto <NSObject>
+ (id)requestWithIdentifier:(NSString *)identifier content:(id)content trigger:(id)trigger;
@end

enum {
    BW_EVENT_RING_CAPACITY = 64,
    BW_MAX_PROTOCOL_TASKS = 64,
    BW_MAX_IPC_CALLS = 64,
    BW_MAX_PUMP_EVENTS = 256
};

static const uint64_t BW_MAX_URL_BYTES = 65536u;
static const uint64_t BW_MAX_TITLE_BYTES = 65536u;
static const uint64_t BW_MAX_SCRIPT_BYTES = 4194304u;
static const uint64_t BW_MAX_MIME_BYTES = 512u;
static const uint64_t BW_MAX_CSP_BYTES = 8192u;
static const uint64_t BW_MAX_BODY_BYTES = 33554432u;
static const uint64_t BW_MAX_ORIGIN_BYTES = 1024u;
static const uint64_t BW_MAX_TEXT_BYTES = 65536u;
static const uint64_t BW_MAX_MENU_JSON_BYTES = 65536u;
static const uint64_t BW_MAX_CLIPBOARD_BYTES = 4194304u;

static NSMutableArray<NSValue *> *bw_windows = nil;
static uint64_t bw_window_id_counter = 0u;
static BOOL bw_app_finished_launching = NO;

static BOOL bw_on_main_thread(void) {
    return [NSThread isMainThread];
}

static NSDate *bw_past_date(void) {
    static NSDate *date = nil;
    if (date == nil) {
        date = [[NSDate alloc] initWithTimeIntervalSince1970:0.0];
    }
    return date;
}

static uint32_t bw_dimension(CGFloat value) {
    if (value <= 0.0) {
        return 0u;
    }
    if (value >= 4294967295.0) {
        return 4294967295u;
    }
    return (uint32_t)value;
}

static uint32_t bw_scale_x100(CGFloat factor) {
    double scaled = (double)factor * 100.0;
    if (scaled <= 0.0) {
        return 0u;
    }
    if (scaled >= 4294967295.0) {
        return 4294967295u;
    }
    return (uint32_t)(scaled + 0.5);
}

static CGFloat bw_primary_height(void) {
    NSArray<NSScreen *> *screens = [NSScreen screens];
    NSScreen *primary = nil;
    if (screens != nil && screens.count > 0u) {
        primary = [screens objectAtIndex:0u];
    } else {
        primary = [NSScreen mainScreen];
    }
    if (primary == nil) {
        return 0.0;
    }
    return primary.frame.size.height;
}

static uint32_t bw_theme_from_appearance(NSAppearance *appearance) {
    if (appearance == nil) {
        return BW_THEME_LIGHT;
    }
    if (@available(macOS 10.14, *)) {
        NSAppearanceName match = [appearance bestMatchFromAppearancesWithNames:@[NSAppearanceNameAqua, NSAppearanceNameDarkAqua]];
        if (match != nil && [match isEqualToString:NSAppearanceNameDarkAqua]) {
            return BW_THEME_DARK;
        }
    }
    return BW_THEME_LIGHT;
}

static BOOL bw_has_crlf(const uint8_t *bytes, uint64_t len) {
    if (bytes == NULL) {
        return NO;
    }
    for (uint64_t i = 0u; i < len; i++) {
        uint8_t b = bytes[i];
        if (b == 0u || b == 10u || b == 13u) {
            return YES;
        }
    }
    return NO;
}

static NSString *bw_decode_utf8(const uint8_t *bytes, uint64_t len) {
    if (len == 0u) {
        return @"";
    }
    if (bytes == NULL) {
        return nil;
    }
    return [[NSString alloc] initWithBytes:bytes length:(NSUInteger)len encoding:NSUTF8StringEncoding];
}

static BOOL bw_is_local_host(NSString *host) {
    if (host == nil) {
        return NO;
    }
    NSString *lower = host.lowercaseString;
    if ([lower isEqualToString:@"localhost"] || [lower isEqualToString:@"127.0.0.1"] || [lower isEqualToString:@"::1"]) {
        return YES;
    }
    return [lower hasSuffix:@".localhost"];
}

static BOOL bw_is_allowed_url(NSURL *url) {
    if (url == nil) {
        return NO;
    }
    NSString *scheme = url.scheme.lowercaseString;
    if (scheme == nil || scheme.length == 0u) {
        return NO;
    }
    if ([scheme isEqualToString:@"bloody"]) {
        NSString *host = url.host.lowercaseString;
        return host != nil && [host isEqualToString:@"localhost"];
    }
    if ([scheme isEqualToString:@"about"]) {
        return [url.absoluteString.lowercaseString isEqualToString:@"about:blank"];
    }
    if ([scheme isEqualToString:@"http"] || [scheme isEqualToString:@"https"]) {
        return bw_is_local_host(url.host);
    }
    return NO;
}

static NSString *bw_origin_from_url(NSURL *url) {
    if (url == nil) {
        return @"";
    }
    NSString *scheme = url.scheme.lowercaseString;
    NSString *host = url.host.lowercaseString;
    if (scheme == nil || scheme.length == 0u || host == nil || host.length == 0u) {
        return @"";
    }
    NSNumber *port = url.port;
    if (port != nil) {
        return [NSString stringWithFormat:@"%@://%@:%@", scheme, host, port];
    }
    return [NSString stringWithFormat:@"%@://%@", scheme, host];
}

static NSData *bw_body_data(id body) {
    if (body == nil) {
        return [NSData data];
    }
    if ([body isKindOfClass:[NSData class]]) {
        return (NSData *)body;
    }
    if ([body isKindOfClass:[NSString class]]) {
        return [(NSString *)body dataUsingEncoding:NSUTF8StringEncoding];
    }
    NSError *jsonError = nil;
    NSData *jsonData = [NSJSONSerialization dataWithJSONObject:body options:NSJSONWritingFragmentsAllowed error:&jsonError];
    if (jsonData != nil) {
        return jsonData;
    }
    NSString *fallback = [body description];
    if (fallback == nil) {
        return nil;
    }
    return [fallback dataUsingEncoding:NSUTF8StringEncoding];
}

static NSString *bw_bootstrap_script(void) {
    return @"(function () {"
           @"  var handlers = window.webkit && window.webkit.messageHandlers;"
           @"  var nativeHandler = handlers ? handlers.bloody : null;"
           @"  window.__BLOODY_POST__ = function (payload) {"
           @"    if (!nativeHandler || typeof nativeHandler.postMessage !== 'function') {"
           @"      return Promise.reject(new Error('bloody ipc unavailable'));"
           @"    }"
           @"    return nativeHandler.postMessage(payload);"
           @"  };"
           @"})();";
}

@interface BWProtocolTask : NSObject
@property (nonatomic, assign) uint64_t requestId;
@property (nonatomic, assign) BOOL delivered;
@property (nonatomic, strong) NSURL *url;
@property (nonatomic, strong) NSData *urlData;
@property (nonatomic, strong) id<WKURLSchemeTask> task;
@end

@implementation BWProtocolTask
@end

@interface BWIPCCall : NSObject
@property (nonatomic, assign) uint64_t callId;
@property (nonatomic, assign) BOOL delivered;
@property (nonatomic, strong) NSData *originData;
@property (nonatomic, strong) NSData *bodyData;
@property (nonatomic, copy) void (^replyHandler)(id _Nullable result, NSString * _Nullable errorMessage);
@end

@implementation BWIPCCall
@end

@interface BWSchemeHandler : NSObject <WKURLSchemeHandler>
@property (nonatomic, weak) BWWindow *owner;
- (instancetype)initWithOwner:(BWWindow *)owner;
@end

@interface BWMessageHandler : NSObject <WKScriptMessageHandlerWithReply>
@property (nonatomic, weak) BWWindow *owner;
- (instancetype)initWithOwner:(BWWindow *)owner;
@end

@interface BWWindow : NSObject <NSWindowDelegate, WKNavigationDelegate> {
    bw_event _events[BW_EVENT_RING_CAPACITY];
    uint32_t _eventHead;
    uint32_t _eventTail;
    uint32_t _eventCount;
}
@property (nonatomic, assign) bw_handle handle;
@property (nonatomic, strong) NSWindow *window;
@property (nonatomic, strong) WKWebView *webView;
@property (nonatomic, strong) WKUserContentController *contentController;
@property (nonatomic, strong) BWSchemeHandler *schemeHandler;
@property (nonatomic, strong) BWMessageHandler *messageHandler;
@property (nonatomic, strong) NSMutableArray<BWProtocolTask *> *protocolTasks;
@property (nonatomic, strong) NSMutableArray<BWIPCCall *> *ipcCalls;
@property (nonatomic, assign) uint64_t windowId;
@property (nonatomic, assign) uint64_t nextRequestId;
@property (nonatomic, assign) uint64_t nextCallId;
@property (nonatomic, assign) BOOL open;
@property (nonatomic, assign) BOOL messageHandlerRegistered;
@property (nonatomic, assign) BOOL closeIntercept;
@property (nonatomic, strong) NSStatusItem *statusItem;
@property (nonatomic, strong) NSMenu *trayMenu;
@property (nonatomic, assign) bw_protocol_callback protocolCallback;
@property (nonatomic, assign) void *protocolContext;
@property (nonatomic, assign) bw_ipc_callback ipcCallback;
@property (nonatomic, assign) void *ipcContext;
- (instancetype)initWithWindowId:(uint64_t)windowId;
- (BOOL)configureWithWidth:(uint32_t)width height:(uint32_t)height flags:(uint32_t)flags title:(NSString *)title url:(NSURL *)url;
- (void)pushEvent:(bw_event)event;
- (void)pushSimpleEvent:(uint32_t)kind flags:(uint32_t)flags;
- (void)trayItemClicked:(NSMenuItem *)sender;
- (BOOL)popEvent:(bw_event *)outEvent;
- (void)handleStartSchemeTask:(id<WKURLSchemeTask>)task;
- (void)handleStopSchemeTask:(id<WKURLSchemeTask>)task;
- (void)handleScriptMessage:(WKScriptMessage *)message replyHandler:(void (^)(id _Nullable result, NSString * _Nullable errorMessage))replyHandler;
- (uint32_t)pollProtocolRequestId:(uint64_t *)outReqId urlBuf:(uint8_t *)urlBuf urlCap:(uint64_t)urlCap outUrlLen:(uint64_t *)outUrlLen;
- (int32_t)respondProtocolWithId:(uint64_t)reqId status:(uint32_t)status mime:(const uint8_t *)mime mimeLen:(uint64_t)mimeLen csp:(const uint8_t *)csp cspLen:(uint64_t)cspLen body:(const uint8_t *)body bodyLen:(uint64_t)bodyLen;
- (uint32_t)pollIpcCallId:(uint64_t *)outCallId originBuf:(uint8_t *)originBuf originCap:(uint64_t)originCap outOriginLen:(uint64_t *)outOriginLen bodyBuf:(uint8_t *)bodyBuf bodyCap:(uint64_t)bodyCap outBodyLen:(uint64_t *)outBodyLen;
- (int32_t)respondIpcWithId:(uint64_t)callId ok:(uint32_t)ok body:(const uint8_t *)body bodyLen:(uint64_t)bodyLen;
- (void)teardown;
@end

@interface BWWindow ()
- (NSUInteger)indexOfProtocolTaskId:(uint64_t)reqId;
- (NSUInteger)indexOfIpcCallId:(uint64_t)callId;
@end

static void *bw_lookup_ptr(bw_handle win) {
    if (win == 0u) {
        return NULL;
    }
    void *ptr = (void *)(uintptr_t)win;
    if (bw_windows == nil) {
        return NULL;
    }
    NSUInteger count = bw_windows.count;
    for (NSUInteger i = 0u; i < count; i++) {
        NSValue *value = [bw_windows objectAtIndex:i];
        if (value.pointerValue == ptr) {
            return ptr;
        }
    }
    return NULL;
}

static void bw_register_window(BWWindow *state) {
    if (bw_windows == nil) {
        bw_windows = [[NSMutableArray alloc] initWithCapacity:8u];
    }
    [bw_windows addObject:[NSValue valueWithPointer:(__bridge void *)state]];
}

static void bw_unregister_window(void *ptr) {
    if (bw_windows == nil || ptr == NULL) {
        return;
    }
    NSUInteger count = bw_windows.count;
    for (NSUInteger i = 0u; i < count; i++) {
        NSValue *value = [bw_windows objectAtIndex:i];
        if (value.pointerValue == ptr) {
            [bw_windows removeObjectAtIndex:i];
            return;
        }
    }
}

@implementation BWWindow

- (instancetype)initWithWindowId:(uint64_t)windowId {
    self = [super init];
    if (self != nil) {
        _windowId = windowId;
        _nextRequestId = 0u;
        _nextCallId = 0u;
        _open = NO;
        _messageHandlerRegistered = NO;
        _eventHead = 0u;
        _eventTail = 0u;
        _eventCount = 0u;
        _closeIntercept = NO;
        _statusItem = nil;
        _trayMenu = nil;
        _protocolTasks = [[NSMutableArray alloc] initWithCapacity:8u];
        _ipcCalls = [[NSMutableArray alloc] initWithCapacity:8u];
        _protocolCallback = NULL;
        _protocolContext = NULL;
        _ipcCallback = NULL;
        _ipcContext = NULL;
    }
    return self;
}

- (BOOL)configureWithWidth:(uint32_t)width height:(uint32_t)height flags:(uint32_t)flags title:(NSString *)title url:(NSURL *)url {
    NSApplication *app = [NSApplication sharedApplication];
    if (app == nil) {
        return NO;
    }
    (void)[app setActivationPolicy:NSApplicationActivationPolicyRegular];
    if (!bw_app_finished_launching) {
        [app finishLaunching];
        bw_app_finished_launching = YES;
    }
    NSWindowStyleMask mask = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable;
    if ((flags & 1u) != 0u) {
        mask |= NSWindowStyleMaskResizable;
    }
    if ((flags & 2u) != 0u) {
        mask = NSWindowStyleMaskBorderless;
        if ((flags & 1u) != 0u) {
            mask |= NSWindowStyleMaskResizable;
        }
    }
    NSRect rect = NSMakeRect(0.0, 0.0, (CGFloat)width, (CGFloat)height);
    NSWindow *window = [[NSWindow alloc] initWithContentRect:rect styleMask:mask backing:NSBackingStoreBuffered defer:NO];
    if (window == nil) {
        return NO;
    }
    window.releasedWhenClosed = NO;
    window.title = title;
    if ((flags & 2u) != 0u) {
        window.movableByWindowBackground = YES;
    }
    if ((flags & 4u) != 0u) {
        window.opaque = NO;
        window.backgroundColor = [NSColor clearColor];
    }
    window.delegate = self;
    self.window = window;

    WKWebViewConfiguration *config = [[WKWebViewConfiguration alloc] init];
    WKUserContentController *ucc = [[WKUserContentController alloc] init];
    config.userContentController = ucc;
    self.contentController = ucc;

    BWSchemeHandler *schemeHandler = [[BWSchemeHandler alloc] initWithOwner:self];
    self.schemeHandler = schemeHandler;
    [config setURLSchemeHandler:schemeHandler forURLScheme:@"bloody"];

    BWMessageHandler *messageHandler = [[BWMessageHandler alloc] initWithOwner:self];
    self.messageHandler = messageHandler;
    WKUserScript *script = [[WKUserScript alloc] initWithSource:bw_bootstrap_script() injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:YES];
    [ucc addUserScript:script];
    if (@available(macOS 11.0, *)) {
        [ucc addScriptMessageHandlerWithReply:messageHandler contentWorld:WKContentWorld.pageWorld name:@"bloody"];
        self.messageHandlerRegistered = YES;
    }

    NSView *content = window.contentView;
    if (content == nil) {
        content = [[NSView alloc] initWithFrame:rect];
        window.contentView = content;
    }
    WKWebView *webView = [[WKWebView alloc] initWithFrame:content.bounds configuration:config];
    if (webView == nil) {
        return NO;
    }
    webView.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    webView.navigationDelegate = self;
    webView.allowsBackForwardNavigationGestures = NO;
    if ((flags & 8u) != 0u) {
        if (@available(macOS 13.3, *)) {
            webView.inspectable = YES;
        }
    }
    if ((flags & 4u) != 0u) {
        if (@available(macOS 12.0, *)) {
            webView.underPageBackgroundColor = [NSColor clearColor];
        }
    }
    self.webView = webView;
    [content addSubview:webView];
    [window center];
    self.open = YES;
    [window makeKeyAndOrderFront:nil];
    if (@available(macOS 14.0, *)) {
        [app activate];
    }
    if (url != nil) {
        [webView loadRequest:[NSURLRequest requestWithURL:url]];
    }
    return YES;
}

- (void)pushEvent:(bw_event)event {
    if (_eventCount >= (uint32_t)BW_EVENT_RING_CAPACITY) {
        _eventHead = (_eventHead + 1u) % (uint32_t)BW_EVENT_RING_CAPACITY;
        _eventCount -= 1u;
    }
    _events[_eventTail] = event;
    _eventTail = (_eventTail + 1u) % (uint32_t)BW_EVENT_RING_CAPACITY;
    _eventCount += 1u;
}

- (void)pushSimpleEvent:(uint32_t)kind flags:(uint32_t)flags {
    NSRect bounds = NSZeroRect;
    if (self.webView != nil) {
        bounds = self.webView.bounds;
    }
    bw_event event;
    event.kind = kind;
    event.flags = flags;
    event.width = bw_dimension(bounds.size.width);
    event.height = bw_dimension(bounds.size.height);
    event.window_id = self.windowId;
    event.payload_len = 0u;
    [self pushEvent:event];
}

- (void)trayItemClicked:(NSMenuItem *)sender {
    if (sender == nil) {
        return;
    }
    if (!self.open) {
        return;
    }
    uint32_t index = 0u;
    if (sender.tag > 0) {
        index = (uint32_t)sender.tag;
    }
    bw_event event;
    event.kind = BW_EVENT_TRAY_CLICK;
    event.flags = index;
    event.width = 0u;
    event.height = 0u;
    event.window_id = self.windowId;
    event.payload_len = 0u;
    [self pushEvent:event];
}

- (BOOL)popEvent:(bw_event *)outEvent {
    if (_eventCount == 0u) {
        return NO;
    }
    if (outEvent != NULL) {
        *outEvent = _events[_eventHead];
    }
    _eventHead = (_eventHead + 1u) % (uint32_t)BW_EVENT_RING_CAPACITY;
    _eventCount -= 1u;
    return YES;
}

- (NSUInteger)indexOfProtocolTaskId:(uint64_t)reqId {
    NSUInteger count = self.protocolTasks.count;
    for (NSUInteger i = 0u; i < count; i++) {
        BWProtocolTask *slot = [self.protocolTasks objectAtIndex:i];
        if (slot.requestId == reqId) {
            return i;
        }
    }
    return NSNotFound;
}

- (NSUInteger)indexOfIpcCallId:(uint64_t)callId {
    NSUInteger count = self.ipcCalls.count;
    for (NSUInteger i = 0u; i < count; i++) {
        BWIPCCall *call = [self.ipcCalls objectAtIndex:i];
        if (call.callId == callId) {
            return i;
        }
    }
    return NSNotFound;
}

- (void)handleStartSchemeTask:(id<WKURLSchemeTask>)task {
    NSURL *url = task.request.URL;
    if (url == nil) {
        NSError *error = [NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorBadURL userInfo:nil];
        [task didFailWithError:error];
        return;
    }
    NSString *scheme = url.scheme.lowercaseString;
    NSString *host = url.host.lowercaseString;
    if (scheme == nil || ![scheme isEqualToString:@"bloody"] || host == nil || ![host isEqualToString:@"localhost"]) {
        NSError *error = [NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorUnsupportedURL userInfo:nil];
        [task didFailWithError:error];
        return;
    }
    NSData *urlData = [url.absoluteString dataUsingEncoding:NSUTF8StringEncoding];
    if (urlData == nil || (uint64_t)urlData.length > BW_MAX_URL_BYTES) {
        NSError *error = [NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorBadURL userInfo:nil];
        [task didFailWithError:error];
        return;
    }
    if (self.protocolTasks.count >= (NSUInteger)BW_MAX_PROTOCOL_TASKS) {
        NSError *error = [NSError errorWithDomain:@"bloody.webview" code:1 userInfo:nil];
        [task didFailWithError:error];
        return;
    }
    self.nextRequestId += 1u;
    if (self.nextRequestId == 0u) {
        self.nextRequestId = 1u;
    }
    uint64_t reqId = self.nextRequestId;
    BWProtocolTask *slot = [[BWProtocolTask alloc] init];
    slot.requestId = reqId;
    slot.url = url;
    slot.urlData = urlData;
    slot.task = task;
    [self.protocolTasks addObject:slot];
    if (self.protocolCallback != NULL) {
        slot.delivered = YES;
        self.protocolCallback(self.protocolContext, self.handle, reqId, (const uint8_t *)urlData.bytes, (uint64_t)urlData.length);
    } else {
        slot.delivered = NO;
        bw_event event;
        event.kind = BW_EVENT_PROTOCOL_READY;
        event.flags = 0u;
        event.width = 0u;
        event.height = 0u;
        event.window_id = self.windowId;
        event.payload_len = (uint64_t)urlData.length;
        [self pushEvent:event];
    }
}

- (void)handleStopSchemeTask:(id<WKURLSchemeTask>)task {
    NSUInteger count = self.protocolTasks.count;
    for (NSUInteger i = 0u; i < count; i++) {
        BWProtocolTask *slot = [self.protocolTasks objectAtIndex:i];
        if (slot.task == task || [slot.task isEqual:task]) {
            [self.protocolTasks removeObjectAtIndex:i];
            return;
        }
    }
}

- (void)handleScriptMessage:(WKScriptMessage *)message replyHandler:(void (^)(id _Nullable result, NSString * _Nullable errorMessage))replyHandler {
    if (replyHandler == nil) {
        return;
    }
    if (message == nil || message.frameInfo == nil || !message.frameInfo.isMainFrame) {
        replyHandler(nil, @"ipc rejected: main frame only");
        return;
    }
    NSURLRequest *frameRequest = message.frameInfo.request;
    NSURL *frameURL = frameRequest != nil ? frameRequest.URL : nil;
    if (frameURL == nil) {
        replyHandler(nil, @"ipc rejected: missing origin");
        return;
    }
    NSString *scheme = frameURL.scheme.lowercaseString;
    if (scheme == nil) {
        replyHandler(nil, @"ipc rejected: missing scheme");
        return;
    }
    if ([scheme isEqualToString:@"http"] || [scheme isEqualToString:@"https"]) {
        if (!bw_is_local_host(frameURL.host)) {
            replyHandler(nil, @"ipc rejected: origin host");
            return;
        }
    } else if ([scheme isEqualToString:@"bloody"]) {
        NSString *host = frameURL.host.lowercaseString;
        if (host == nil || ![host isEqualToString:@"localhost"]) {
            replyHandler(nil, @"ipc rejected: origin host");
            return;
        }
    } else {
        replyHandler(nil, @"ipc rejected: origin scheme");
        return;
    }
    NSString *origin = bw_origin_from_url(frameURL);
    NSData *originData = [origin dataUsingEncoding:NSUTF8StringEncoding];
    if (originData == nil || originData.length == 0u || (uint64_t)originData.length > BW_MAX_ORIGIN_BYTES) {
        replyHandler(nil, @"ipc rejected: origin encoding");
        return;
    }
    NSData *bodyData = bw_body_data(message.body);
    if (bodyData == nil) {
        replyHandler(nil, @"ipc rejected: payload encoding");
        return;
    }
    if ((uint64_t)bodyData.length > BW_MAX_BODY_BYTES) {
        replyHandler(nil, @"ipc rejected: payload too large");
        return;
    }
    if (self.ipcCalls.count >= (NSUInteger)BW_MAX_IPC_CALLS) {
        replyHandler(nil, @"ipc rejected: too many pending calls");
        return;
    }
    self.nextCallId += 1u;
    if (self.nextCallId == 0u) {
        self.nextCallId = 1u;
    }
    uint64_t callId = self.nextCallId;
    BWIPCCall *call = [[BWIPCCall alloc] init];
    call.callId = callId;
    call.originData = originData;
    call.bodyData = bodyData;
    call.replyHandler = replyHandler;
    [self.ipcCalls addObject:call];
    if (self.ipcCallback != NULL) {
        call.delivered = YES;
        self.ipcCallback(self.ipcContext, self.handle, callId, (const uint8_t *)originData.bytes, (uint64_t)originData.length, (const uint8_t *)bodyData.bytes, (uint64_t)bodyData.length);
    } else {
        call.delivered = NO;
        bw_event event;
        event.kind = BW_EVENT_IPC_READY;
        event.flags = 0u;
        event.width = 0u;
        event.height = 0u;
        event.window_id = self.windowId;
        event.payload_len = (uint64_t)bodyData.length;
        [self pushEvent:event];
    }
}

- (uint32_t)pollProtocolRequestId:(uint64_t *)outReqId urlBuf:(uint8_t *)urlBuf urlCap:(uint64_t)urlCap outUrlLen:(uint64_t *)outUrlLen {
    NSUInteger count = self.protocolTasks.count;
    for (NSUInteger i = 0u; i < count; i++) {
        BWProtocolTask *slot = [self.protocolTasks objectAtIndex:i];
        if (slot.delivered) {
            continue;
        }
        NSData *urlData = slot.urlData;
        uint64_t len = (uint64_t)urlData.length;
        if (len > urlCap) {
            *outReqId = slot.requestId;
            *outUrlLen = len;
            return BW_POLL_TRUNCATED;
        }
        if (len > 0u && urlBuf != NULL) {
            [urlData getBytes:urlBuf length:(NSUInteger)len];
        }
        *outReqId = slot.requestId;
        *outUrlLen = len;
        slot.delivered = YES;
        return BW_POLL_READY;
    }
    return BW_POLL_NONE;
}

- (int32_t)respondProtocolWithId:(uint64_t)reqId status:(uint32_t)status mime:(const uint8_t *)mime mimeLen:(uint64_t)mimeLen csp:(const uint8_t *)csp cspLen:(uint64_t)cspLen body:(const uint8_t *)body bodyLen:(uint64_t)bodyLen {
    NSString *mimeString = nil;
    if (mimeLen > 0u) {
        if (bw_has_crlf(mime, mimeLen)) {
            return BW_ERR_INVALID_PAYLOAD;
        }
        mimeString = bw_decode_utf8(mime, mimeLen);
        if (mimeString == nil || mimeString.length == 0u) {
            return BW_ERR_INVALID_PAYLOAD;
        }
    } else {
        mimeString = @"application/octet-stream";
    }
    NSString *cspString = nil;
    if (cspLen > 0u) {
        if (bw_has_crlf(csp, cspLen)) {
            return BW_ERR_INVALID_PAYLOAD;
        }
        cspString = bw_decode_utf8(csp, cspLen);
        if (cspString == nil) {
            return BW_ERR_INVALID_PAYLOAD;
        }
    }
    NSUInteger index = [self indexOfProtocolTaskId:reqId];
    if (index == NSNotFound) {
        return BW_ERR_STALE_REQUEST;
    }
    BWProtocolTask *slot = [self.protocolTasks objectAtIndex:index];
    NSURL *url = slot.url;
    if (url == nil) {
        url = [NSURL URLWithString:@"bloody://localhost/"];
    }
    NSMutableDictionary<NSString *, NSString *> *headers = [[NSMutableDictionary alloc] initWithCapacity:5u];
    [headers setObject:mimeString forKey:@"Content-Type"];
    [headers setObject:[NSString stringWithFormat:@"%llu", (unsigned long long)bodyLen] forKey:@"Content-Length"];
    [headers setObject:@"no-store" forKey:@"Cache-Control"];
    [headers setObject:@"nosniff" forKey:@"X-Content-Type-Options"];
    if (cspString != nil) {
        [headers setObject:cspString forKey:@"Content-Security-Policy"];
    }
    uint32_t statusCode = status == 0u ? 200u : status;
    if (statusCode < 100u || statusCode > 599u) {
        statusCode = 500u;
    }
    NSHTTPURLResponse *response = [[NSHTTPURLResponse alloc] initWithURL:url statusCode:(NSInteger)statusCode HTTPVersion:@"HTTP/1.1" headerFields:headers];
    NSData *bodyData = nil;
    if (bodyLen > 0u) {
        bodyData = [NSData dataWithBytes:body length:(NSUInteger)bodyLen];
    } else {
        bodyData = [NSData data];
    }
    [slot.task didReceiveResponse:response];
    if ([self indexOfProtocolTaskId:reqId] == NSNotFound) {
        return BW_ERR_STALE_REQUEST;
    }
    if (bodyData.length > 0u) {
        [slot.task didReceiveData:bodyData];
        if ([self indexOfProtocolTaskId:reqId] == NSNotFound) {
            return BW_ERR_STALE_REQUEST;
        }
    }
    [slot.task didFinish];
    NSUInteger finalIndex = [self indexOfProtocolTaskId:reqId];
    if (finalIndex != NSNotFound) {
        [self.protocolTasks removeObjectAtIndex:finalIndex];
    }
    return BW_OK;
}

- (uint32_t)pollIpcCallId:(uint64_t *)outCallId originBuf:(uint8_t *)originBuf originCap:(uint64_t)originCap outOriginLen:(uint64_t *)outOriginLen bodyBuf:(uint8_t *)bodyBuf bodyCap:(uint64_t)bodyCap outBodyLen:(uint64_t *)outBodyLen {
    NSUInteger count = self.ipcCalls.count;
    for (NSUInteger i = 0u; i < count; i++) {
        BWIPCCall *call = [self.ipcCalls objectAtIndex:i];
        if (call.delivered) {
            continue;
        }
        NSData *originData = call.originData;
        NSData *bodyData = call.bodyData;
        uint64_t originLen = (uint64_t)originData.length;
        uint64_t bodyLen = (uint64_t)bodyData.length;
        if (originLen > originCap || bodyLen > bodyCap) {
            *outCallId = call.callId;
            *outOriginLen = originLen;
            *outBodyLen = bodyLen;
            return BW_POLL_TRUNCATED;
        }
        if (originLen > 0u && originBuf != NULL) {
            [originData getBytes:originBuf length:(NSUInteger)originLen];
        }
        if (bodyLen > 0u && bodyBuf != NULL) {
            [bodyData getBytes:bodyBuf length:(NSUInteger)bodyLen];
        }
        *outCallId = call.callId;
        *outOriginLen = originLen;
        *outBodyLen = bodyLen;
        call.delivered = YES;
        return BW_POLL_READY;
    }
    return BW_POLL_NONE;
}

- (int32_t)respondIpcWithId:(uint64_t)callId ok:(uint32_t)ok body:(const uint8_t *)body bodyLen:(uint64_t)bodyLen {
    NSString *message = nil;
    if (bodyLen > 0u) {
        message = bw_decode_utf8(body, bodyLen);
        if (message == nil) {
            return BW_ERR_INVALID_PAYLOAD;
        }
    } else {
        message = @"";
    }
    NSUInteger index = [self indexOfIpcCallId:callId];
    if (index == NSNotFound) {
        return BW_ERR_STALE_REQUEST;
    }
    BWIPCCall *call = [self.ipcCalls objectAtIndex:index];
    [self.ipcCalls removeObjectAtIndex:index];
    void (^handler)(id _Nullable, NSString * _Nullable) = call.replyHandler;
    if (handler == nil) {
        return BW_OK;
    }
    if (ok != 0u) {
        handler(message, nil);
    } else {
        handler(nil, message.length > 0u ? message : @"ipc error");
    }
    return BW_OK;
}

- (void)teardown {
    self.open = NO;
    self.closeIntercept = NO;
    NSStatusItem *statusItem = self.statusItem;
    if (statusItem != nil) {
        [[NSStatusBar systemStatusBar] removeStatusItem:statusItem];
        self.statusItem = nil;
    }
    self.trayMenu = nil;
    NSWindow *window = self.window;
    WKWebView *webView = self.webView;
    WKUserContentController *ucc = self.contentController;
    if (window != nil) {
        window.delegate = nil;
    }
    if (webView != nil) {
        webView.navigationDelegate = nil;
    }
    if (ucc != nil) {
        if (self.messageHandlerRegistered) {
            if (@available(macOS 11.0, *)) {
                [ucc removeScriptMessageHandlerForName:@"bloody" contentWorld:WKContentWorld.pageWorld];
            }
            self.messageHandlerRegistered = NO;
        }
        [ucc removeAllUserScripts];
    }
    NSArray<BWProtocolTask *> *tasks = [self.protocolTasks copy];
    [self.protocolTasks removeAllObjects];
    NSError *cancelError = [NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorCancelled userInfo:nil];
    for (BWProtocolTask *slot in tasks) {
        [slot.task didFailWithError:cancelError];
    }
    NSArray<BWIPCCall *> *calls = [self.ipcCalls copy];
    [self.ipcCalls removeAllObjects];
    for (BWIPCCall *call in calls) {
        void (^handler)(id _Nullable, NSString * _Nullable) = call.replyHandler;
        if (handler != nil) {
            handler(nil, @"window destroyed");
        }
    }
    if (webView != nil) {
        [webView stopLoading];
    }
    if (window != nil) {
        [window orderOut:nil];
        [window close];
    }
    self.webView = nil;
    self.window = nil;
    self.contentController = nil;
    self.schemeHandler = nil;
    self.messageHandler = nil;
    self.protocolCallback = NULL;
    self.protocolContext = NULL;
    self.ipcCallback = NULL;
    self.ipcContext = NULL;
}

- (void)windowDidResize:(NSNotification *)notification {
    (void)notification;
    NSRect bounds = NSZeroRect;
    if (self.webView != nil) {
        bounds = self.webView.bounds;
    }
    bw_event event;
    event.kind = BW_EVENT_RESIZE;
    event.flags = 0u;
    event.width = bw_dimension(bounds.size.width);
    event.height = bw_dimension(bounds.size.height);
    event.window_id = self.windowId;
    event.payload_len = 0u;
    [self pushEvent:event];
}

- (void)windowDidBecomeKey:(NSNotification *)notification {
    (void)notification;
    bw_event event;
    event.kind = BW_EVENT_FOCUS;
    event.flags = 1u;
    event.width = 0u;
    event.height = 0u;
    event.window_id = self.windowId;
    event.payload_len = 0u;
    [self pushEvent:event];
}

- (void)windowDidResignKey:(NSNotification *)notification {
    (void)notification;
    bw_event event;
    event.kind = BW_EVENT_FOCUS;
    event.flags = 0u;
    event.width = 0u;
    event.height = 0u;
    event.window_id = self.windowId;
    event.payload_len = 0u;
    [self pushEvent:event];
}

- (BOOL)windowShouldClose:(NSWindow *)sender {
    (void)sender;
    if (!self.open) {
        return YES;
    }
    if (!self.closeIntercept) {
        return YES;
    }
    [self pushSimpleEvent:BW_EVENT_CLOSE_REQUESTED flags:0u];
    return NO;
}

- (void)windowWillClose:(NSNotification *)notification {
    (void)notification;
    if (!self.open) {
        return;
    }
    self.open = NO;
    NSRect bounds = NSZeroRect;
    if (self.webView != nil) {
        bounds = self.webView.bounds;
    }
    bw_event event;
    event.kind = BW_EVENT_CLOSE;
    event.flags = 0u;
    event.width = bw_dimension(bounds.size.width);
    event.height = bw_dimension(bounds.size.height);
    event.window_id = self.windowId;
    event.payload_len = 0u;
    [self pushEvent:event];
}

- (void)webView:(WKWebView *)webView decidePolicyForNavigationAction:(WKNavigationAction *)navigationAction decisionHandler:(void (^)(WKNavigationActionPolicy))decisionHandler {
    (void)webView;
    if (decisionHandler == nil) {
        return;
    }
    if (navigationAction == nil || navigationAction.targetFrame == nil) {
        decisionHandler(WKNavigationActionPolicyCancel);
        return;
    }
    NSURLRequest *request = navigationAction.request;
    NSURL *url = request != nil ? request.URL : nil;
    if (bw_is_allowed_url(url)) {
        decisionHandler(WKNavigationActionPolicyAllow);
    } else {
        decisionHandler(WKNavigationActionPolicyCancel);
    }
}

@end

@implementation BWSchemeHandler

- (instancetype)initWithOwner:(BWWindow *)owner {
    self = [super init];
    if (self != nil) {
        _owner = owner;
    }
    return self;
}

- (void)webView:(WKWebView *)webView startURLSchemeTask:(id<WKURLSchemeTask>)urlSchemeTask {
    (void)webView;
    BWWindow *owner = self.owner;
    if (owner == nil) {
        NSError *error = [NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorCancelled userInfo:nil];
        [urlSchemeTask didFailWithError:error];
        return;
    }
    [owner handleStartSchemeTask:urlSchemeTask];
}

- (void)webView:(WKWebView *)webView stopURLSchemeTask:(id<WKURLSchemeTask>)urlSchemeTask {
    (void)webView;
    BWWindow *owner = self.owner;
    if (owner == nil) {
        return;
    }
    [owner handleStopSchemeTask:urlSchemeTask];
}

@end

@implementation BWMessageHandler

- (instancetype)initWithOwner:(BWWindow *)owner {
    self = [super init];
    if (self != nil) {
        _owner = owner;
    }
    return self;
}

- (void)userContentController:(WKUserContentController *)userContentController didReceiveScriptMessage:(WKScriptMessage *)message replyHandler:(void (^)(id _Nullable reply, NSString * _Nullable errorMessage))replyHandler {
    (void)userContentController;
    BWWindow *owner = self.owner;
    if (owner == nil) {
        if (replyHandler != nil) {
            replyHandler(nil, @"window unavailable");
        }
        return;
    }
    [owner handleScriptMessage:message replyHandler:replyHandler];
}

@end

uint32_t bw_abi_version(void) {
    return 1u;
}

bw_handle bw_window_create(uint32_t width, uint32_t height, uint32_t flags, const uint8_t *title, uint64_t title_len, const uint8_t *url, uint64_t url_len) {
    if (!bw_on_main_thread()) {
        return 0u;
    }
    if (title_len > BW_MAX_TITLE_BYTES || url_len > BW_MAX_URL_BYTES) {
        return 0u;
    }
    if ((title_len > 0u && title == NULL) || (url_len > 0u && url == NULL)) {
        return 0u;
    }
    if (width == 0u) {
        width = 1024u;
    }
    if (height == 0u) {
        height = 720u;
    }
    if (width > 16384u) {
        width = 16384u;
    }
    if (height > 16384u) {
        height = 16384u;
    }
    bw_handle handle = 0u;
    @autoreleasepool {
        NSString *titleString = bw_decode_utf8(title, title_len);
        if (titleString == nil) {
            return 0u;
        }
        if (titleString.length == 0u) {
            titleString = @"bloody-web";
        }
        NSURL *initialURL = nil;
        if (url_len > 0u) {
            NSString *urlString = bw_decode_utf8(url, url_len);
            if (urlString == nil) {
                return 0u;
            }
            if (urlString.length > 0u) {
                initialURL = [NSURL URLWithString:urlString];
                if (initialURL == nil || !bw_is_allowed_url(initialURL)) {
                    return 0u;
                }
            }
        }
        bw_window_id_counter += 1u;
        if (bw_window_id_counter == 0u) {
            bw_window_id_counter = 1u;
        }
        BWWindow *state = [[BWWindow alloc] initWithWindowId:bw_window_id_counter];
        if (![state configureWithWidth:width height:height flags:flags title:titleString url:initialURL]) {
            [state teardown];
            return 0u;
        }
        handle = (bw_handle)(uintptr_t)(__bridge_retained void *)state;
        state.handle = handle;
        bw_register_window(state);
    }
    return handle;
}

uint32_t bw_window_pump(bw_handle win) {
    if (!bw_on_main_thread()) {
        void *statePtr = bw_lookup_ptr(win);
        BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
        return (state != nil && state.open) ? 1u : 0u;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil) {
        return 0u;
    }
    NSApplication *app = [NSApplication sharedApplication];
    NSDate *past = bw_past_date();
    NSRunLoop *loop = [NSRunLoop mainRunLoop];
    (void)[loop runMode:NSDefaultRunLoopMode beforeDate:past];
    NSUInteger processed = 0u;
    while (processed < (NSUInteger)BW_MAX_PUMP_EVENTS) {
        NSEvent *event = [app nextEventMatchingMask:NSEventMaskAny untilDate:past inMode:NSDefaultRunLoopMode dequeue:YES];
        if (event == nil) {
            break;
        }
        [app sendEvent:event];
        processed += 1u;
    }
    return state.open ? 1u : 0u;
}

uint32_t bw_window_poll_event(bw_handle win, bw_event *out) {
    if (out == NULL) {
        return 0u;
    }
    bw_event zeroEvent;
    zeroEvent.kind = BW_EVENT_NONE;
    zeroEvent.flags = 0u;
    zeroEvent.width = 0u;
    zeroEvent.height = 0u;
    zeroEvent.window_id = 0u;
    zeroEvent.payload_len = 0u;
    *out = zeroEvent;
    if (!bw_on_main_thread()) {
        return 0u;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil) {
        return 0u;
    }
    bw_event event;
    if ([state popEvent:&event]) {
        *out = event;
        return 1u;
    }
    return 0u;
}

int32_t bw_window_eval_js(bw_handle win, const uint8_t *script, uint64_t script_len) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.webView == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (script_len > BW_MAX_SCRIPT_BYTES) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (script_len > 0u && script == NULL) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    int32_t rc = BW_OK;
    @autoreleasepool {
        NSString *source = bw_decode_utf8(script, script_len);
        if (source == nil) {
            rc = BW_ERR_INVALID_PAYLOAD;
        } else {
            [state.webView evaluateJavaScript:source completionHandler:nil];
        }
    }
    return rc;
}

int32_t bw_window_navigate(bw_handle win, const uint8_t *url, uint64_t url_len) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.webView == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (url == NULL || url_len == 0u || url_len > BW_MAX_URL_BYTES) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    int32_t rc = BW_OK;
    @autoreleasepool {
        NSString *urlString = bw_decode_utf8(url, url_len);
        if (urlString == nil) {
            rc = BW_ERR_INVALID_PAYLOAD;
        } else {
            NSURL *parsed = [NSURL URLWithString:urlString];
            if (parsed == nil || !bw_is_allowed_url(parsed)) {
                rc = BW_ERR_PROTOCOL_REJECTED;
            } else {
                [state.webView loadRequest:[NSURLRequest requestWithURL:parsed]];
            }
        }
    }
    return rc;
}

int32_t bw_window_set_title(bw_handle win, const uint8_t *title, uint64_t title_len) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (title_len > BW_MAX_TITLE_BYTES) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (title_len > 0u && title == NULL) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    int32_t rc = BW_OK;
    @autoreleasepool {
        NSString *titleString = bw_decode_utf8(title, title_len);
        if (titleString == nil) {
            rc = BW_ERR_INVALID_PAYLOAD;
        } else {
            state.window.title = titleString;
        }
    }
    return rc;
}

uint64_t bw_window_native_view(bw_handle win) {
    if (!bw_on_main_thread()) {
        return 0u;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.webView == nil) {
        return 0u;
    }
    return (uint64_t)(uintptr_t)(__bridge void *)state.webView;
}

void bw_window_destroy(bw_handle win) {
    if (!bw_on_main_thread()) {
        return;
    }
    if (win == 0u) {
        return;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil) {
        return;
    }
    bw_unregister_window(statePtr);
    @autoreleasepool {
        BWWindow *owned = (__bridge_transfer BWWindow *)statePtr;
        [owned teardown];
    }
}

int32_t bw_window_set_protocol_handler(bw_handle win, bw_protocol_callback cb, void *ctx) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    state.protocolCallback = cb;
    state.protocolContext = ctx;
    return BW_OK;
}

int32_t bw_window_set_ipc_handler(bw_handle win, bw_ipc_callback cb, void *ctx) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    state.ipcCallback = cb;
    state.ipcContext = ctx;
    return BW_OK;
}

uint32_t bw_window_poll_protocol_request(bw_handle win, uint64_t *out_req_id, uint8_t *url_buf, uint64_t url_cap, uint64_t *out_url_len) {
    if (out_req_id != NULL) {
        *out_req_id = 0u;
    }
    if (out_url_len != NULL) {
        *out_url_len = 0u;
    }
    if (out_req_id == NULL || out_url_len == NULL) {
        return BW_POLL_INVALID;
    }
    if (url_buf == NULL && url_cap > 0u) {
        return BW_POLL_INVALID;
    }
    if (!bw_on_main_thread()) {
        return BW_POLL_INVALID;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil) {
        return BW_POLL_INVALID;
    }
    return [state pollProtocolRequestId:out_req_id urlBuf:url_buf urlCap:url_cap outUrlLen:out_url_len];
}

int32_t bw_window_respond_protocol(bw_handle win, uint64_t req_id, uint32_t status, const uint8_t *mime, uint64_t mime_len, const uint8_t *csp, uint64_t csp_len, const uint8_t *body, uint64_t body_len) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (req_id == 0u) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (mime_len > BW_MAX_MIME_BYTES || csp_len > BW_MAX_CSP_BYTES || body_len > BW_MAX_BODY_BYTES) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if ((mime_len > 0u && mime == NULL) || (csp_len > 0u && csp == NULL) || (body_len > 0u && body == NULL)) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    int32_t rc = BW_OK;
    @autoreleasepool {
        rc = [state respondProtocolWithId:req_id status:status mime:mime mimeLen:mime_len csp:csp cspLen:csp_len body:body bodyLen:body_len];
    }
    return rc;
}

uint32_t bw_window_poll_ipc(bw_handle win, uint64_t *out_call_id, uint8_t *origin_buf, uint64_t origin_cap, uint64_t *out_origin_len, uint8_t *body_buf, uint64_t body_cap, uint64_t *out_body_len) {
    if (out_call_id != NULL) {
        *out_call_id = 0u;
    }
    if (out_origin_len != NULL) {
        *out_origin_len = 0u;
    }
    if (out_body_len != NULL) {
        *out_body_len = 0u;
    }
    if (out_call_id == NULL || out_origin_len == NULL || out_body_len == NULL) {
        return BW_POLL_INVALID;
    }
    if ((origin_buf == NULL && origin_cap > 0u) || (body_buf == NULL && body_cap > 0u)) {
        return BW_POLL_INVALID;
    }
    if (!bw_on_main_thread()) {
        return BW_POLL_INVALID;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil) {
        return BW_POLL_INVALID;
    }
    return [state pollIpcCallId:out_call_id originBuf:origin_buf originCap:origin_cap outOriginLen:out_origin_len bodyBuf:body_buf bodyCap:body_cap outBodyLen:out_body_len];
}

int32_t bw_window_respond_ipc(bw_handle win, uint64_t call_id, uint32_t ok, const uint8_t *body, uint64_t body_len) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (call_id == 0u) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (body_len > BW_MAX_BODY_BYTES) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (body_len > 0u && body == NULL) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    int32_t rc = BW_OK;
    @autoreleasepool {
        rc = [state respondIpcWithId:call_id ok:ok body:body bodyLen:body_len];
    }
    return rc;
}

uint32_t bw_abi_features(void) {
    return (uint32_t)(BW_FEAT_WINDOW_V2 | BW_FEAT_DESKTOP_NATIVE | BW_FEAT_WAKE);
}

int32_t bw_window_show(bw_handle win) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    [state.window makeKeyAndOrderFront:nil];
    return BW_OK;
}

int32_t bw_window_hide(bw_handle win) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    [state.window orderOut:nil];
    return BW_OK;
}

int32_t bw_window_focus(bw_handle win) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    NSApplication *app = [NSApplication sharedApplication];
    [state.window makeKeyAndOrderFront:nil];
    if (@available(macOS 14.0, *)) {
        [app activate];
    }
    return BW_OK;
}

int32_t bw_window_minimize(bw_handle win) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    [state.window miniaturize:nil];
    return BW_OK;
}

int32_t bw_window_unminimize(bw_handle win) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    [state.window deminiaturize:nil];
    return BW_OK;
}

int32_t bw_window_maximize(bw_handle win) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (![state.window isZoomed]) {
        [state.window zoom:nil];
    }
    return BW_OK;
}

int32_t bw_window_unmaximize(bw_handle win) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    if ([state.window isZoomed]) {
        [state.window zoom:nil];
    }
    return BW_OK;
}

int32_t bw_window_set_fullscreen(bw_handle win, uint32_t enabled) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    BOOL want = enabled != 0u;
    BOOL isFull = (state.window.styleMask & NSWindowStyleMaskFullScreen) != 0u;
    if (want != isFull) {
        [state.window toggleFullScreen:nil];
    }
    return BW_OK;
}

int32_t bw_window_center(bw_handle win) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    [state.window center];
    return BW_OK;
}

int32_t bw_window_set_size(bw_handle win, uint32_t width, uint32_t height) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (width == 0u || height == 0u) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (width > 16384u) {
        width = 16384u;
    }
    if (height > 16384u) {
        height = 16384u;
    }
    NSRect frame = state.window.frame;
    frame.size = NSMakeSize((CGFloat)width, (CGFloat)height);
    [state.window setFrame:frame display:YES];
    return BW_OK;
}

int32_t bw_window_set_position(bw_handle win, int32_t x, int32_t y) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    NSArray<NSScreen *> *screens = [NSScreen screens];
    if (screens == nil || screens.count == 0u) {
        return BW_ERR_WINDOW_FAILED;
    }
    CGFloat primaryHeight = bw_primary_height();
    NSRect frame = state.window.frame;
    CGFloat bottomY = primaryHeight - (CGFloat)y - frame.size.height;
    [state.window setFrameOrigin:NSMakePoint((CGFloat)x, bottomY)];
    return BW_OK;
}

int32_t bw_window_set_min_size(bw_handle win, uint32_t width, uint32_t height) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (width > 16384u) {
        width = 16384u;
    }
    if (height > 16384u) {
        height = 16384u;
    }
    state.window.contentMinSize = NSMakeSize((CGFloat)width, (CGFloat)height);
    return BW_OK;
}

int32_t bw_window_set_max_size(bw_handle win, uint32_t width, uint32_t height) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (width == 0u || width > 16384u) {
        width = 16384u;
    }
    if (height == 0u || height > 16384u) {
        height = 16384u;
    }
    state.window.contentMaxSize = NSMakeSize((CGFloat)width, (CGFloat)height);
    return BW_OK;
}

int32_t bw_window_set_resizable(bw_handle win, uint32_t enabled) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    NSWindowStyleMask mask = state.window.styleMask;
    if (enabled != 0u) {
        mask |= NSWindowStyleMaskResizable;
    } else {
        mask &= ~NSWindowStyleMaskResizable;
    }
    state.window.styleMask = mask;
    return BW_OK;
}

int32_t bw_window_set_decorations(bw_handle win, uint32_t enabled) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    NSWindowStyleMask mask = state.window.styleMask;
    if (enabled != 0u) {
        mask |= NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable;
    } else {
        mask &= ~(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable);
    }
    state.window.styleMask = mask;
    return BW_OK;
}

int32_t bw_window_set_always_on_top(bw_handle win, uint32_t enabled) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    state.window.level = enabled != 0u ? NSFloatingWindowLevel : NSNormalWindowLevel;
    return BW_OK;
}

int32_t bw_window_set_skip_taskbar(bw_handle win, uint32_t enabled) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    NSWindowCollectionBehavior behavior = state.window.collectionBehavior;
    if (enabled != 0u) {
        behavior |= NSWindowCollectionBehaviorTransient | NSWindowCollectionBehaviorIgnoresCycle;
    } else {
        behavior &= ~(NSWindowCollectionBehaviorTransient | NSWindowCollectionBehaviorIgnoresCycle);
    }
    state.window.collectionBehavior = behavior;
    return BW_OK;
}

int32_t bw_window_set_shadow(bw_handle win, uint32_t enabled) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    state.window.hasShadow = enabled != 0u;
    return BW_OK;
}

int32_t bw_window_set_theme(bw_handle win, uint32_t theme) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (theme != BW_THEME_SYSTEM && theme != BW_THEME_LIGHT && theme != BW_THEME_DARK) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (@available(macOS 10.14, *)) {
        if (theme == BW_THEME_SYSTEM) {
            state.window.appearance = nil;
        } else if (theme == BW_THEME_LIGHT) {
            state.window.appearance = [NSAppearance appearanceNamed:NSAppearanceNameAqua];
        } else {
            state.window.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
        }
    }
    uint32_t resolved = bw_theme_from_appearance(state.window.effectiveAppearance);
    [state pushSimpleEvent:BW_EVENT_THEME_CHANGED flags:resolved];
    return BW_OK;
}

int32_t bw_window_start_dragging(bw_handle win) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    NSApplication *app = [NSApplication sharedApplication];
    NSEvent *event = app.currentEvent;
    if (event == nil) {
        return BW_ERR_WINDOW_FAILED;
    }
    [state.window performWindowDragWithEvent:event];
    return BW_OK;
}

int32_t bw_window_open_devtools(bw_handle win) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.webView == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (@available(macOS 13.3, *)) {
        state.webView.inspectable = YES;
        SEL selector = NSSelectorFromString(@"_setInspectorVisible:");
        if (selector != NULL && [state.webView respondsToSelector:selector]) {
            typedef void (*BWInspectorCall)(void *, SEL, BOOL);
            BWInspectorCall call = (BWInspectorCall)(void *)objc_msgSend;
            call((__bridge void *)state.webView, selector, YES);
        }
        return BW_OK;
    }
    return BW_ERR_NOT_IMPLEMENTED;
}

int32_t bw_window_get_rect(bw_handle win, bw_rect *out) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    if (out == NULL) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    NSRect frame = state.window.frame;
    CGFloat primaryHeight = bw_primary_height();
    bw_rect rect;
    rect.x = (int32_t)frame.origin.x;
    rect.y = (int32_t)(primaryHeight - frame.origin.y - frame.size.height);
    rect.width = bw_dimension(frame.size.width);
    rect.height = bw_dimension(frame.size.height);
    *out = rect;
    return BW_OK;
}

uint32_t bw_window_get_scale_x100(bw_handle win) {
    if (!bw_on_main_thread()) {
        return 0u;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return 0u;
    }
    return bw_scale_x100(state.window.backingScaleFactor);
}

uint32_t bw_window_get_theme(bw_handle win) {
    if (!bw_on_main_thread()) {
        return 0u;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return 0u;
    }
    return bw_theme_from_appearance(state.window.effectiveAppearance);
}

uint32_t bw_window_monitor_count(bw_handle win) {
    if (!bw_on_main_thread()) {
        return 0u;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return 0u;
    }
    NSArray<NSScreen *> *screens = [NSScreen screens];
    if (screens == nil) {
        return 0u;
    }
    NSUInteger count = screens.count;
    if (count > 4294967295u) {
        return 4294967295u;
    }
    return (uint32_t)count;
}

int32_t bw_window_get_monitor(bw_handle win, uint32_t index, bw_monitor_info *out) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    if (out == NULL) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    NSArray<NSScreen *> *screens = [NSScreen screens];
    if (screens == nil || (NSUInteger)index >= screens.count) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    NSScreen *screen = [screens objectAtIndex:(NSUInteger)index];
    NSRect frame = screen.frame;
    CGFloat primaryHeight = bw_primary_height();
    bw_monitor_info info;
    info.x = (int32_t)frame.origin.x;
    info.y = (int32_t)(primaryHeight - frame.origin.y - frame.size.height);
    info.width = bw_dimension(frame.size.width);
    info.height = bw_dimension(frame.size.height);
    info.scale_x100 = bw_scale_x100(screen.backingScaleFactor);
    info.is_primary = index == 0u ? 1u : 0u;
    *out = info;
    return BW_OK;
}

int32_t bw_window_set_close_intercept(bw_handle win, uint32_t enabled) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    state.closeIntercept = enabled != 0u;
    return BW_OK;
}

int32_t bw_window_wake(bw_handle win) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    NSEvent *event = [NSEvent otherEventWithType:NSEventTypeApplicationDefined location:NSZeroPoint modifierFlags:0 timestamp:[[NSProcessInfo processInfo] systemUptime] windowNumber:0 context:nil subtype:0 data1:0 data2:0];
    if (event == nil) {
        return BW_ERR_WINDOW_FAILED;
    }
    [NSApp postEvent:event atStart:YES];
    return BW_OK;
}

int32_t bw_dialog_open_file(bw_handle win, const uint8_t *title, uint64_t title_len, uint32_t multiple, uint32_t directory, uint8_t *out_buf, uint64_t out_cap, uint64_t *out_len) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (out_len == NULL) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    *out_len = 0u;
    if (out_buf == NULL && out_cap > 0u) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (title_len > BW_MAX_TEXT_BYTES) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (title_len > 0u && title == NULL) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    int32_t rc = BW_OK;
    @autoreleasepool {
        NSString *titleString = bw_decode_utf8(title, title_len);
        if (titleString == nil) {
            return BW_ERR_INVALID_PAYLOAD;
        }
        NSOpenPanel *panel = [NSOpenPanel openPanel];
        if (panel == nil) {
            return BW_ERR_HOST_UNAVAILABLE;
        }
        if (titleString.length > 0u) {
            panel.title = titleString;
        }
        panel.allowsMultipleSelection = multiple != 0u;
        panel.canChooseFiles = directory == 0u;
        panel.canChooseDirectories = directory != 0u;
        NSInteger response = [panel runModal];
        if (response != NSModalResponseOK) {
            *out_len = 0u;
            rc = BW_OK;
        } else {
            NSArray<NSURL *> *urls = panel.URLs;
            NSMutableString *joined = [[NSMutableString alloc] init];
            BOOL first = YES;
            for (NSURL *url in urls) {
                NSString *path = url.path;
                if (path == nil || path.length == 0u) {
                    continue;
                }
                if (!first) {
                    [joined appendString:@"\n"];
                }
                [joined appendString:path];
                first = NO;
            }
            NSData *data = [joined dataUsingEncoding:NSUTF8StringEncoding];
            if (data == nil) {
                return BW_ERR_INVALID_PAYLOAD;
            }
            uint64_t len = (uint64_t)data.length;
            *out_len = len;
            if (len > out_cap) {
                return BW_ERR_INVALID_PAYLOAD;
            }
            if (len > 0u) {
                if (out_buf == NULL) {
                    return BW_ERR_INVALID_PAYLOAD;
                }
                [data getBytes:out_buf length:(NSUInteger)len];
            }
            rc = BW_OK;
        }
    }
    return rc;
}

int32_t bw_dialog_save_file(bw_handle win, const uint8_t *title, uint64_t title_len, const uint8_t *default_name, uint64_t default_name_len, uint8_t *out_buf, uint64_t out_cap, uint64_t *out_len) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (out_len == NULL) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    *out_len = 0u;
    if (out_buf == NULL && out_cap > 0u) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (title_len > BW_MAX_TEXT_BYTES || default_name_len > BW_MAX_TEXT_BYTES) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if ((title_len > 0u && title == NULL) || (default_name_len > 0u && default_name == NULL)) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    int32_t rc = BW_OK;
    @autoreleasepool {
        NSString *titleString = bw_decode_utf8(title, title_len);
        NSString *defaultString = bw_decode_utf8(default_name, default_name_len);
        if (titleString == nil || defaultString == nil) {
            return BW_ERR_INVALID_PAYLOAD;
        }
        NSSavePanel *panel = [NSSavePanel savePanel];
        if (panel == nil) {
            return BW_ERR_HOST_UNAVAILABLE;
        }
        if (titleString.length > 0u) {
            panel.title = titleString;
        }
        if (defaultString.length > 0u) {
            panel.nameFieldStringValue = defaultString;
        }
        NSInteger response = [panel runModal];
        if (response != NSModalResponseOK) {
            *out_len = 0u;
            rc = BW_OK;
        } else {
            NSURL *url = panel.URL;
            NSString *path = url != nil ? url.path : nil;
            if (path == nil || path.length == 0u) {
                *out_len = 0u;
                rc = BW_OK;
            } else {
                NSData *data = [path dataUsingEncoding:NSUTF8StringEncoding];
                if (data == nil) {
                    return BW_ERR_INVALID_PAYLOAD;
                }
                uint64_t len = (uint64_t)data.length;
                *out_len = len;
                if (len > out_cap) {
                    return BW_ERR_INVALID_PAYLOAD;
                }
                if (len > 0u) {
                    if (out_buf == NULL) {
                        return BW_ERR_INVALID_PAYLOAD;
                    }
                    [data getBytes:out_buf length:(NSUInteger)len];
                }
                rc = BW_OK;
            }
        }
    }
    return rc;
}

int32_t bw_dialog_message(bw_handle win, const uint8_t *title, uint64_t title_len, const uint8_t *body, uint64_t body_len, uint32_t kind) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (kind != BW_DIALOG_INFO && kind != BW_DIALOG_WARNING && kind != BW_DIALOG_ERROR) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (title_len > BW_MAX_TEXT_BYTES || body_len > BW_MAX_TEXT_BYTES) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if ((title_len > 0u && title == NULL) || (body_len > 0u && body == NULL)) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    int32_t rc = BW_OK;
    @autoreleasepool {
        NSString *titleString = bw_decode_utf8(title, title_len);
        NSString *bodyString = bw_decode_utf8(body, body_len);
        if (titleString == nil || bodyString == nil) {
            return BW_ERR_INVALID_PAYLOAD;
        }
        NSAlert *alert = [[NSAlert alloc] init];
        alert.messageText = titleString;
        alert.informativeText = bodyString;
        if (kind == BW_DIALOG_WARNING) {
            alert.alertStyle = NSAlertStyleWarning;
        } else if (kind == BW_DIALOG_ERROR) {
            alert.alertStyle = NSAlertStyleCritical;
        } else {
            alert.alertStyle = NSAlertStyleInformational;
        }
        [alert addButtonWithTitle:@"OK"];
        (void)[alert runModal];
        rc = BW_OK;
    }
    return rc;
}

int32_t bw_clipboard_read(uint8_t *out_buf, uint64_t out_cap, uint64_t *out_len) {
    if (!bw_on_main_thread()) {
        return BW_ERR_HOST_UNAVAILABLE;
    }
    if (out_len == NULL) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    *out_len = 0u;
    if (out_buf == NULL && out_cap > 0u) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    int32_t rc = BW_OK;
    @autoreleasepool {
        NSPasteboard *pasteboard = [NSPasteboard generalPasteboard];
        if (pasteboard == nil) {
            rc = BW_ERR_HOST_UNAVAILABLE;
        } else {
            NSString *text = [pasteboard stringForType:NSPasteboardTypeString];
            if (text == nil || text.length == 0u) {
                *out_len = 0u;
                rc = BW_OK;
            } else {
                NSData *data = [text dataUsingEncoding:NSUTF8StringEncoding];
                if (data == nil) {
                    rc = BW_ERR_INVALID_PAYLOAD;
                } else {
                    uint64_t len = (uint64_t)data.length;
                    *out_len = len;
                    if (len > out_cap || (len > 0u && out_buf == NULL)) {
                        rc = BW_ERR_INVALID_PAYLOAD;
                    } else if (len > 0u) {
                        [data getBytes:out_buf length:(NSUInteger)len];
                    }
                }
            }
        }
    }
    return rc;
}

int32_t bw_clipboard_write(const uint8_t *text, uint64_t text_len) {
    if (!bw_on_main_thread()) {
        return BW_ERR_HOST_UNAVAILABLE;
    }
    if (text_len > BW_MAX_CLIPBOARD_BYTES) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if (text_len > 0u && text == NULL) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    int32_t rc = BW_OK;
    @autoreleasepool {
        NSString *string = bw_decode_utf8(text, text_len);
        if (string == nil) {
            return BW_ERR_INVALID_PAYLOAD;
        }
        NSPasteboard *pasteboard = [NSPasteboard generalPasteboard];
        if (pasteboard == nil) {
            return BW_ERR_HOST_UNAVAILABLE;
        }
        [pasteboard clearContents];
        if (![pasteboard setString:string forType:NSPasteboardTypeString]) {
            rc = BW_ERR_HOST_UNAVAILABLE;
        }
    }
    return rc;
}

int32_t bw_notify_send(const uint8_t *title, uint64_t title_len, const uint8_t *body, uint64_t body_len) {
    if (!bw_on_main_thread()) {
        return BW_ERR_HOST_UNAVAILABLE;
    }
    if (title_len > BW_MAX_TEXT_BYTES || body_len > BW_MAX_TEXT_BYTES) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if ((title_len > 0u && title == NULL) || (body_len > 0u && body == NULL)) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    int32_t rc = BW_OK;
    @autoreleasepool {
        NSString *titleString = bw_decode_utf8(title, title_len);
        NSString *bodyString = bw_decode_utf8(body, body_len);
        if (titleString == nil || bodyString == nil) {
            return BW_ERR_INVALID_PAYLOAD;
        }
        NSBundle *bundle = [NSBundle mainBundle];
        NSString *bundleId = bundle.bundleIdentifier;
        BOOL bundled = bundleId != nil && bundleId.length > 0u && [bundle.bundleURL.pathExtension.lowercaseString isEqualToString:@"app"];
        Class centerClass = NSClassFromString(@"UNUserNotificationCenter");
        Class contentClass = NSClassFromString(@"UNMutableNotificationContent");
        Class requestClass = NSClassFromString(@"UNNotificationRequest");
        if (!bundled || centerClass == nil || contentClass == nil || requestClass == nil) {
            return BW_ERR_HOST_UNAVAILABLE;
        }
        @try {
            id<BWUNCenterClassProto> centerType = (id<BWUNCenterClassProto>)centerClass;
            id centerRaw = [centerType currentNotificationCenter];
            if (centerRaw == nil) {
                rc = BW_ERR_HOST_UNAVAILABLE;
            } else {
                id contentRaw = [[contentClass alloc] init];
                if (contentRaw == nil) {
                    rc = BW_ERR_HOST_UNAVAILABLE;
                } else {
                    id<BWUNContentProto> content = (id<BWUNContentProto>)contentRaw;
                    [content setTitle:titleString];
                    [content setBody:bodyString];
                    id<BWUNRequestClassProto> requestType = (id<BWUNRequestClassProto>)requestClass;
                    id request = [requestType requestWithIdentifier:@"bloody.notify" content:contentRaw trigger:nil];
                    if (request == nil) {
                        rc = BW_ERR_HOST_UNAVAILABLE;
                    } else {
                        id<BWUNCenterProto> center = (id<BWUNCenterProto>)centerRaw;
                        [center requestAuthorizationWithOptions:(NSUInteger)(4u | 2u) completionHandler:^(BOOL granted, NSError *error) {
                            (void)granted;
                            (void)error;
                        }];
                        [center addNotificationRequest:request withCompletionHandler:^(NSError *error) {
                            (void)error;
                        }];
                    }
                }
            }
        } @catch (NSException *exception) {
            (void)exception;
            rc = BW_ERR_HOST_UNAVAILABLE;
        }
    }
    return rc;
}

int32_t bw_tray_set(bw_handle win, const uint8_t *tooltip, uint64_t tooltip_len, const uint8_t *menu_json, uint64_t menu_json_len) {
    if (!bw_on_main_thread()) {
        return BW_ERR_WINDOW_FAILED;
    }
    void *statePtr = bw_lookup_ptr(win);
    BWWindow *__unsafe_unretained state = (__bridge BWWindow *)statePtr;
    if (state == nil || state.window == nil) {
        return BW_ERR_INVALID_HANDLE;
    }
    if (tooltip_len > BW_MAX_TEXT_BYTES || menu_json_len > BW_MAX_MENU_JSON_BYTES) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    if ((tooltip_len > 0u && tooltip == NULL) || (menu_json_len > 0u && menu_json == NULL)) {
        return BW_ERR_INVALID_PAYLOAD;
    }
    int32_t rc = BW_OK;
    @autoreleasepool {
        NSString *tooltipString = bw_decode_utf8(tooltip, tooltip_len);
        if (tooltipString == nil) {
            return BW_ERR_INVALID_PAYLOAD;
        }
        NSArray *entries = nil;
        if (menu_json_len > 0u) {
            NSData *jsonData = [NSData dataWithBytes:menu_json length:(NSUInteger)menu_json_len];
            NSError *jsonError = nil;
            id parsed = [NSJSONSerialization JSONObjectWithData:jsonData options:0 error:&jsonError];
            if (parsed == nil || ![parsed isKindOfClass:[NSArray class]]) {
                return BW_ERR_INVALID_PAYLOAD;
            }
            entries = (NSArray *)parsed;
        }
        if (state.statusItem != nil) {
            [[NSStatusBar systemStatusBar] removeStatusItem:state.statusItem];
            state.statusItem = nil;
            state.trayMenu = nil;
        }
        if (tooltip_len == 0u && menu_json_len == 0u) {
            rc = BW_OK;
        } else {
            NSStatusBar *bar = [NSStatusBar systemStatusBar];
            NSStatusItem *item = bar != nil ? [bar statusItemWithLength:NSSquareStatusItemLength] : nil;
            if (item == nil) {
                rc = BW_ERR_HOST_UNAVAILABLE;
            } else {
                NSButton *button = item.button;
                if (button != nil) {
                    button.toolTip = tooltipString.length > 0u ? tooltipString : nil;
                    if (@available(macOS 11.0, *)) {
                        NSImage *icon = [NSImage imageWithSystemSymbolName:@"globe" accessibilityDescription:@"bloody-web"];
                        if (icon != nil) {
                            icon.template = YES;
                            button.image = icon;
                        } else {
                            button.title = @"B";
                        }
                    } else {
                        button.title = @"B";
                    }
                }
                if (entries != nil) {
                    NSMenu *menu = [[NSMenu alloc] initWithTitle:@"bloody-web"];
                    menu.autoenablesItems = NO;
                    NSUInteger actionIndex = 0u;
                    for (id rawEntry in entries) {
                        if ([rawEntry isKindOfClass:[NSString class]]) {
                            NSString *label = (NSString *)rawEntry;
                            if (label.length == 0u) {
                                continue;
                            }
                            NSMenuItem *menuItem = [[NSMenuItem alloc] initWithTitle:label action:@selector(trayItemClicked:) keyEquivalent:@""];
                            menuItem.target = state;
                            menuItem.tag = (NSInteger)actionIndex;
                            actionIndex += 1u;
                            [menu addItem:menuItem];
                            continue;
                        }
                        if (![rawEntry isKindOfClass:[NSDictionary class]]) {
                            continue;
                        }
                        NSDictionary *entry = (NSDictionary *)rawEntry;
                        id separatorFlag = entry[@"separator"];
                        if ([separatorFlag isKindOfClass:[NSNumber class]] && [(NSNumber *)separatorFlag boolValue]) {
                            [menu addItem:[NSMenuItem separatorItem]];
                            continue;
                        }
                        id labelValue = entry[@"label"];
                        if (![labelValue isKindOfClass:[NSString class]]) {
                            labelValue = entry[@"title"];
                        }
                        if (![labelValue isKindOfClass:[NSString class]]) {
                            continue;
                        }
                        NSString *label = (NSString *)labelValue;
                        if (label.length == 0u) {
                            continue;
                        }
                        NSMenuItem *menuItem = [[NSMenuItem alloc] initWithTitle:label action:@selector(trayItemClicked:) keyEquivalent:@""];
                        menuItem.target = state;
                        menuItem.tag = (NSInteger)actionIndex;
                        actionIndex += 1u;
                        id disabledFlag = entry[@"disabled"];
                        if ([disabledFlag isKindOfClass:[NSNumber class]] && [(NSNumber *)disabledFlag boolValue]) {
                            menuItem.enabled = NO;
                        }
                        [menu addItem:menuItem];
                    }
                    item.menu = menu;
                    state.trayMenu = menu;
                }
                state.statusItem = item;
                rc = BW_OK;
            }
        }
    }
    return rc;
}
