#include "WebKitLibrary.hpp"

#include <string>
#include <vector>

#include <haylen/native/posix/SystemLibrary.hpp>

#include "../WebViewFailure.hpp"

namespace webview_plugin {

WebKitLibrary::WebKitLibrary() {
    haylen::native::SystemLibrary library("libwebkit2gtk-4.1.so.0", {"libwebkit2gtk-4.0.so.37"});
    library.find(atkPlugNew, "atk_plug_new");
    library.find(atkPlugSetChild, "atk_plug_set_child");
    library.find(atkPlugGetId, "atk_plug_get_id");
    library.find(gdkDisplayGetDefault, "gdk_display_get_default");
    library.find(gdkSetAllowedBackends, "gdk_set_allowed_backends");
    library.find(gdkX11DisplayGetXdisplay, "gdk_x11_display_get_xdisplay");
    library.find(gdkEventNew, "gdk_event_new");
    library.find(gdkEventFree, "gdk_event_free");
    library.find(gdkWindowAddFilter, "gdk_window_add_filter");
    library.find(gdkWindowRemoveFilter, "gdk_window_remove_filter");
    library.find(gdkWindowGetDisplay, "gdk_window_get_display");
    library.find(gdkWindowGetEvents, "gdk_window_get_events");
    library.find(gdkWindowSetEvents, "gdk_window_set_events");
    library.find(gdkX11WindowGetXid, "gdk_x11_window_get_xid");
    library.find(gtkContainerAdd, "gtk_container_add");
    library.find(gtkDisableSetlocale, "gtk_disable_setlocale");
    library.find(gtkInitCheck, "gtk_init_check");
    library.find(gtkPlugNew, "gtk_plug_new");
    library.find(gtkWidgetAddEvents, "gtk_widget_add_events");
    library.find(gtkWidgetDestroy, "gtk_widget_destroy");
    library.find(gtkWidgetGetAccessible, "gtk_widget_get_accessible");
    library.find(gtkWidgetGetWindow, "gtk_widget_get_window");
    library.find(gtkWidgetGrabFocus, "gtk_widget_grab_focus");
    library.find(gtkWidgetSetVisible, "gtk_widget_set_visible");
    library.find(gtkWidgetShowAll, "gtk_widget_show_all");
    library.find(gtkWindowGetType, "gtk_window_get_type");
    library.find(jscValueIsString, "jsc_value_is_string");
    library.find(jscValueToString, "jsc_value_to_string");
    library.find(webkitJavascriptResultGetJsValue, "webkit_javascript_result_get_js_value");
    library.find(webkitNavigationActionGetRequest, "webkit_navigation_action_get_request");
    library.find(webkitNavigationPolicyDecisionGetNavigationAction, "webkit_navigation_policy_decision_get_navigation_action");
    library.find(webkitNetworkErrorQuark, "webkit_network_error_quark");
    library.find(webkitPolicyDecisionIgnore, "webkit_policy_decision_ignore");
    library.find(webkitPolicyDecisionUse, "webkit_policy_decision_use");
    library.find(webkitSecurityManagerRegisterUriSchemeAsCorsEnabled, "webkit_security_manager_register_uri_scheme_as_cors_enabled");
    library.find(webkitSecurityManagerRegisterUriSchemeAsSecure, "webkit_security_manager_register_uri_scheme_as_secure");
    library.find(webkitSecurityManagerUriSchemeIsSecure, "webkit_security_manager_uri_scheme_is_secure");
    library.find(webkitUriRequestGetUri, "webkit_uri_request_get_uri");
    library.find(webkitUriSchemeRequestFinishError, "webkit_uri_scheme_request_finish_error");
    library.find(webkitUriSchemeRequestFinishWithResponse, "webkit_uri_scheme_request_finish_with_response");
    library.find(webkitUriSchemeRequestGetPath, "webkit_uri_scheme_request_get_path");
    library.find(webkitUriSchemeRequestGetWebView, "webkit_uri_scheme_request_get_web_view");
    library.find(webkitUriSchemeResponseNew, "webkit_uri_scheme_response_new");
    library.find(webkitUriSchemeResponseSetContentType, "webkit_uri_scheme_response_set_content_type");
    library.find(webkitUriSchemeResponseSetStatus, "webkit_uri_scheme_response_set_status");
    library.find(webkitUserContentManagerAddScript, "webkit_user_content_manager_add_script");
    library.find(webkitUserContentManagerNew, "webkit_user_content_manager_new");
    library.find(webkitUserContentManagerRegisterScriptMessageHandler, "webkit_user_content_manager_register_script_message_handler");
    library.find(webkitUserScriptNew, "webkit_user_script_new");
    library.find(webkitUserScriptUnref, "webkit_user_script_unref");
    library.find(webkitWebContextGetDefault, "webkit_web_context_get_default");
    library.find(webkitWebContextGetSecurityManager, "webkit_web_context_get_security_manager");
    library.find(webkitWebContextGetWebsiteDataManager, "webkit_web_context_get_website_data_manager");
    library.find(webkitWebContextRegisterUriScheme, "webkit_web_context_register_uri_scheme");
    library.find(webkitWebViewCanGoBack, "webkit_web_view_can_go_back");
    library.find(webkitWebViewCanGoForward, "webkit_web_view_can_go_forward");
    library.find(webkitWebViewEvaluateJavascript, "webkit_web_view_evaluate_javascript");
    library.find(webkitWebViewEvaluateJavascriptFinish, "webkit_web_view_evaluate_javascript_finish");
    library.find(webkitWebViewGetBackForwardList, "webkit_web_view_get_back_forward_list");
    library.find(webkitWebViewGetTitle, "webkit_web_view_get_title");
    library.find(webkitWebViewGetUri, "webkit_web_view_get_uri");
    library.find(webkitWebViewGetUserContentManager, "webkit_web_view_get_user_content_manager");
    library.find(webkitWebViewGoBack, "webkit_web_view_go_back");
    library.find(webkitWebViewGoForward, "webkit_web_view_go_forward");
    library.find(webkitWebViewLoadHtml, "webkit_web_view_load_html");
    library.find(webkitWebViewLoadUri, "webkit_web_view_load_uri");
    library.find(webkitWebViewNewWithUserContentManager, "webkit_web_view_new_with_user_content_manager");
    library.find(webkitWebViewReload, "webkit_web_view_reload");
    library.find(webkitWebViewStopLoading, "webkit_web_view_stop_loading");
    library.find(webkitWebsiteDataManagerClear, "webkit_website_data_manager_clear");
    library.find(webkitWebsiteDataManagerClearFinish, "webkit_website_data_manager_clear_finish");
    library.find(webkitWebsiteDataManagerGetItpEnabled, "webkit_website_data_manager_get_itp_enabled");
    if (!library.isComplete()) {
        const std::vector<std::string>& missing = library.getMissing();
        throw WebViewFailure("A web view of Linux shows its pages through WebKitGTK 2.40 or newer for GTK 3, and this system lacks \"" + missing.front() + "\". Install its package, such as \"libwebkit2gtk-4.1-0\" on Debian and Ubuntu.", "unsupported", {{"missing", missing}});
    }
}

} // namespace webview_plugin
