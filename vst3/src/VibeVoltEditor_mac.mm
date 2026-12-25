#ifdef __APPLE__

#include "VibeVoltEditor.h"
#include "VibeVoltPlugin.h"

#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>

#include <cstring>

@interface VibeVoltMessageHandler : NSObject <WKScriptMessageHandler, WKNavigationDelegate>
@property(nonatomic, assign) std::function<void(const std::string&)> onMessage;
@property(nonatomic, assign) std::function<void()> onReady;
@end

@implementation VibeVoltMessageHandler
- (void)userContentController:(WKUserContentController*)userContentController
      didReceiveScriptMessage:(WKScriptMessage*)message {
  if (!self.onMessage) return;
  if ([message.body isKindOfClass:[NSString class]]) {
    self.onMessage([(NSString*)message.body UTF8String]);
  }
}

- (void)webView:(WKWebView*)webView didFinishNavigation:(WKNavigation*)navigation {
  if (self.onReady) self.onReady();
}
@end

namespace VibeVolt {

struct VibeVoltEditor::Impl {
  WKWebView* webView = nil;
  VibeVoltMessageHandler* handler = nil;
  bool pageReady = false;
};

VibeVoltEditor::VibeVoltEditor(VibeVoltController* controller, PresetManager* presets)
    : EditorView(controller), impl_(std::make_shared<Impl>()), presets_(presets) {
  rect = Steinberg::ViewRect(0, 0, 1024, 600);
}

VibeVoltEditor::~VibeVoltEditor() {
  removed();
}

Steinberg::tresult PLUGIN_API VibeVoltEditor::isPlatformTypeSupported(Steinberg::FIDString type) {
  if (type && std::strcmp(type, Steinberg::kPlatformTypeNSView) == 0) {
    return Steinberg::kResultTrue;
  }
  return Steinberg::kResultFalse;
}

Steinberg::tresult PLUGIN_API VibeVoltEditor::checkSizeConstraint(Steinberg::ViewRect* r) {
  if (!r) return Steinberg::kInvalidArgument;
  if (r->getWidth() < 760) r->right = r->left + 760;
  if (r->getHeight() < 440) r->bottom = r->top + 440;
  return Steinberg::kResultTrue;
}

Steinberg::tresult PLUGIN_API VibeVoltEditor::attached(void* parent, Steinberg::FIDString type) {
  if (isPlatformTypeSupported(type) != Steinberg::kResultTrue) {
    return Steinberg::kResultFalse;
  }

  NSView* parentView = (__bridge NSView*)parent;
  WKWebViewConfiguration* config = [[WKWebViewConfiguration alloc] init];
  WKUserContentController* ucc = [[WKUserContentController alloc] init];

  impl_->handler = [[VibeVoltMessageHandler alloc] init];
  impl_->handler.onMessage = [this](const std::string& msg) { handleWebMessage(msg); };
  impl_->handler.onReady = [this]() {
    impl_->pageReady = true;
    if (auto* ctrlPtr = dynamic_cast<VibeVoltController*>(getController())) {
      if (!ctrlPtr->getCachedStateJson().empty()) {
        pushStudioStateToUi(ctrlPtr->getCachedStateJson());
      }
      if (ctrlPtr->hasHostTempo()) {
        pushHostTempoToUi(ctrlPtr->getHostTempo(), ctrlPtr->isHostPlaying(), true);
      }
    }
  };
  [ucc addScriptMessageHandler:impl_->handler name:@"vibevolt"];

  NSString* bootNs = [NSString stringWithUTF8String:buildBootstrapScript().c_str()];
  WKUserScript* userScript = [[WKUserScript alloc] initWithSource:bootNs
                                                    injectionTime:WKUserScriptInjectionTimeAtDocumentStart
                                                 forMainFrameOnly:YES];
  [ucc addUserScript:userScript];
  config.userContentController = ucc;

  impl_->webView = [[WKWebView alloc] initWithFrame:parentView.bounds configuration:config];
  impl_->webView.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
  impl_->webView.navigationDelegate = impl_->handler;
  [parentView addSubview:impl_->webView];

  std::error_code ec;
  const auto uiPath = presets_ ? presets_->getAppFilePath("ui.html") : std::filesystem::path{};
  if (!uiPath.empty() && std::filesystem::is_regular_file(uiPath, ec)) {
    NSString* uiNs = [NSString stringWithUTF8String:uiPath.string().c_str()];
    NSString* appDirNs = [NSString stringWithUTF8String:presets_->getAppDirUtf8().c_str()];
    [impl_->webView loadFileURL:[NSURL fileURLWithPath:uiNs]
        allowingReadAccessToURL:[NSURL fileURLWithPath:appDirNs isDirectory:YES]];
  } else {
    NSString* msgNs = [NSString stringWithUTF8String:buildMissingAppHtml().c_str()];
    [impl_->webView loadHTMLString:msgNs baseURL:nil];
  }

  return EditorView::attached(parent, type);
}

Steinberg::tresult PLUGIN_API VibeVoltEditor::removed() {
  if (impl_->webView) {
    [impl_->webView.configuration.userContentController removeScriptMessageHandlerForName:@"vibevolt"];
    [impl_->webView removeFromSuperview];
    impl_->webView = nil;
  }
  impl_->handler = nil;
  impl_->pageReady = false;
  return EditorView::removed();
}

Steinberg::tresult PLUGIN_API VibeVoltEditor::onSize(Steinberg::ViewRect* newSize) {
  auto res = EditorView::onSize(newSize);
  if (impl_->webView && newSize) {
    impl_->webView.frame = NSMakeRect(0, 0, newSize->getWidth(), newSize->getHeight());
  }
  return res;
}

void VibeVoltEditor::evalScript(const std::string& js) {
  if (!impl_->webView) return;
  NSString* nsJs = [NSString stringWithUTF8String:js.c_str()];
  [impl_->webView evaluateJavaScript:nsJs completionHandler:nil];
}

} // namespace VibeVolt

#endif // __APPLE__
