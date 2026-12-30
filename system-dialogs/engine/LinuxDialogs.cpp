#include "LinuxDialogs.hpp"

#include <cctype>
#include <chrono>
#include <format>
#include <fstream>

#include <haylen/native/posix/SystemLibrary.hpp>

namespace system_dialogs_plugin {

LinuxDialogs::LinuxDialogs(SystemDialogsBridge value) : bridge(std::move(value)) {}

LinuxDialogs::~LinuxDialogs() {
    const std::unordered_map<std::uint64_t, Shown> closing = std::exchange(shown, {});
    for (const auto& [call, dialog] : closing) {
        close(dialog);
    }
    if (parent != nullptr) {
        gtk.unref(parent);
    }
}

void LinuxDialogs::show(std::uint64_t call, DialogsRequest request) {
    if (!load()) {
        bridge.fail(call, failure->code, failure->message, failure->data);
        return;
    }
    if (request.method == DialogsRequest::Method::Message) {
        showMessage(call, std::move(request));
        return;
    }
    showChooser(call, std::move(request));
}

void LinuxDialogs::cancel(std::uint64_t call) {
    const auto found = shown.find(call);
    if (found == shown.end()) {
        return;
    }
    const Shown closing = std::move(found->second);
    shown.erase(found);
    close(closing);
}

// A message is a widget, which GTK destroys, while a file chooser is an object that the dialogs own.
void LinuxDialogs::close(const Shown& closing) const {
    if (!closing.chooser) {
        gtk.destroyWidget(closing.dialog);
        return;
    }
    gtk.destroyChooser(closing.dialog);
    gtk.unref(closing.dialog);
}

// GTK draws with X11 like the window of the app, even in a Wayland session, so its dialogs can stay over that window, and it leaves the locale of the process alone, which Lua formats numbers with.
bool LinuxDialogs::load() {
    if (loaded || failure) {
        return loaded;
    }
    const std::vector<std::string> missing = findFunctions();
    if (!missing.empty()) {
        failure = {.message = "The dialogs of Linux need GTK 3.20 or later, and this system lacks \"" + missing.front() + "\". Install its package, such as \"libgtk-3-0t64\" on Debian and Ubuntu.", .code = "unsupported", .data = {{"missing", missing}}};
        return false;
    }

    // The process starts GTK once, so the display is open where an app before this one or another plugin started it.
    if (gtk.getDefaultDisplay() == nullptr) {
        gtk.setAllowedBackends("x11");
        gtk.disableSetlocale();
        if (gtk.initCheck(nullptr, nullptr) == 0) {
            failure = {.message = "GTK 3 could not connect to the display of the app.", .code = "failed", .data = nullptr};
            return false;
        }
    }
    loaded = true;
    return true;
}

// The library of GTK finds the functions of GDK, GObject and GLib through its dependencies.
std::vector<std::string> LinuxDialogs::findFunctions() {
    haylen::native::SystemLibrary library("libgtk-3.so.0");
    library.find(gtk.setAllowedBackends, "gdk_set_allowed_backends");
    library.find(gtk.disableSetlocale, "gtk_disable_setlocale");
    library.find(gtk.initCheck, "gtk_init_check");
    library.find(gtk.newMessageDialog, "gtk_message_dialog_new");
    library.find(gtk.setSecondaryText, "gtk_message_dialog_format_secondary_text");
    library.find(gtk.addButton, "gtk_dialog_add_button");
    library.find(gtk.setDefaultResponse, "gtk_dialog_set_default_response");
    library.find(gtk.realize, "gtk_widget_realize");
    library.find(gtk.getWindow, "gtk_widget_get_window");
    library.find(gtk.showWidget, "gtk_widget_show");
    library.find(gtk.destroyWidget, "gtk_widget_destroy");
    library.find(gtk.getDefaultDisplay, "gdk_display_get_default");
    library.find(gtk.newForeignWindow, "gdk_x11_window_foreign_new_for_display");
    library.find(gtk.setTransientFor, "gdk_window_set_transient_for");
    library.find(gtk.newChooser, "gtk_file_chooser_native_new");
    library.find(gtk.setChooserModal, "gtk_native_dialog_set_modal");
    library.find(gtk.showChooser, "gtk_native_dialog_show");
    library.find(gtk.destroyChooser, "gtk_native_dialog_destroy");
    library.find(gtk.setSelectMultiple, "gtk_file_chooser_set_select_multiple");
    library.find(gtk.setCurrentName, "gtk_file_chooser_set_current_name");
    library.find(gtk.setCurrentFolder, "gtk_file_chooser_set_current_folder");
    library.find(gtk.setOverwriteConfirmation, "gtk_file_chooser_set_do_overwrite_confirmation");
    library.find(gtk.getFilenames, "gtk_file_chooser_get_filenames");
    library.find(gtk.addFilter, "gtk_file_chooser_add_filter");
    library.find(gtk.newFilter, "gtk_file_filter_new");
    library.find(gtk.setFilterName, "gtk_file_filter_set_name");
    library.find(gtk.addPattern, "gtk_file_filter_add_pattern");
    library.find(gtk.addMimeType, "gtk_file_filter_add_mime_type");
    library.find(gtk.getSpecialFolder, "g_get_user_special_dir");
    library.find(gtk.connect, "g_signal_connect_data");
    library.find(gtk.unref, "g_object_unref");
    library.find(gtk.freeMemory, "g_free");
    library.find(gtk.freeList, "g_slist_free");
    return library.getMissing();
}

// The title leads the message in bold where there is one, and the buttons answer with their number.
void LinuxDialogs::showMessage(std::uint64_t call, DialogsRequest request) {
    int type = kInfoMessage;
    switch (request.kind) {
    case DialogsRequest::Kind::Info:
        break;
    case DialogsRequest::Kind::Warning:
        type = kWarningMessage;
        break;
    case DialogsRequest::Kind::Error:
        type = kErrorMessage;
        break;
    }
    const bool titled = !request.title.empty();
    void* dialog = gtk.newMessageDialog(nullptr, kModal, type, kNoButtons, "%s", titled ? request.title.c_str() : request.text.c_str());
    if (titled) {
        gtk.setSecondaryText(dialog, "%s", request.text.c_str());
    }
    for (std::size_t index = 0; index < request.buttons.size(); ++index) {
        gtk.addButton(dialog, request.buttons[index].c_str(), static_cast<int>(index) + 1);
    }
    gtk.setDefaultResponse(dialog, 1);
    gtk.connect(dialog, "response", reinterpret_cast<void (*)()>(&messageResponded), this, nullptr, 0);
    shown.emplace(call, Shown{.dialog = dialog, .chooser = false, .request = std::move(request)});

    gtk.realize(dialog);
    placeOverApp(dialog);
    gtk.showWidget(dialog);
}

// Every chooser is a file chooser of an action, and the pickers of files and of a place to save take the filters of the app.
void LinuxDialogs::showChooser(std::uint64_t call, DialogsRequest request) {
    const DialogsRequest::Method method = request.method;
    const int action = getAction(method);
    void* chooser = gtk.newChooser(request.title.empty() ? nullptr : request.title.c_str(), nullptr, action, nullptr, nullptr);
    if (action == kOpenAction) {
        gtk.setSelectMultiple(chooser, request.multiple ? 1 : 0);
    }
    if (method == DialogsRequest::Method::SaveFile) {
        gtk.setCurrentName(chooser, request.name.c_str());
        gtk.setOverwriteConfirmation(chooser, 1);
    }
    if (method == DialogsRequest::Method::OpenPhotos) {
        addImageFilter(chooser);
    } else {
        addFilters(chooser, request.filters);
    }

    gtk.setChooserModal(chooser, 1);
    gtk.connect(chooser, "response", reinterpret_cast<void (*)()>(&chooserResponded), this, nullptr, 0);
    shown.emplace(call, Shown{.dialog = chooser, .chooser = true, .request = std::move(request)});
    gtk.showChooser(chooser);
}

// The pickers of files and of photos open files, and only a save and a folder take actions of their own.
int LinuxDialogs::getAction(DialogsRequest::Method method) noexcept {
    if (method == DialogsRequest::Method::SaveFile) {
        return kSaveAction;
    }
    if (method == DialogsRequest::Method::OpenFolder) {
        return kFolderAction;
    }
    return kOpenAction;
}

void LinuxDialogs::addFilters(void* chooser, const std::vector<DialogsRequest::Filter>& filters) const {
    for (const DialogsRequest::Filter& filter : filters) {
        void* chooserFilter = gtk.newFilter();
        gtk.setFilterName(chooserFilter, filter.name.c_str());
        for (const std::string& extension : filter.extensions) {
            gtk.addPattern(chooserFilter, toPattern(extension).c_str());
        }
        gtk.addFilter(chooser, chooserFilter);
    }
}

// The photos of Linux are image files, so the chooser of images opens in the Pictures folder of the person.
void LinuxDialogs::addImageFilter(void* chooser) const {
    void* images = gtk.newFilter();
    gtk.setFilterName(images, "Images");
    gtk.addMimeType(images, "image/*");
    gtk.addFilter(chooser, images);
    const char* pictures = gtk.getSpecialFolder(kPicturesFolder);
    if (pictures != nullptr) {
        gtk.setCurrentFolder(chooser, pictures);
    }
}

// The message stays over the X11 window of the app, whose GDK wrapper the dialogs keep.
void LinuxDialogs::placeOverApp(void* dialog) {
    const HaylenPlatformNativeHandlesHandles handles = parent == nullptr ? bridge.getHandles() : HaylenPlatformNativeHandlesHandles{};
    if (handles.system == HAYLEN_PLATFORM_NATIVE_HANDLES_SYSTEM_X11) {
        parent = gtk.newForeignWindow(gtk.getDefaultDisplay(), static_cast<unsigned long>(handles.window));
    }
    if (parent != nullptr) {
        gtk.setTransientFor(gtk.getWindow(dialog), parent);
    }
}

void LinuxDialogs::messageResponded(void* dialog, int response, void* data) {
    static_cast<LinuxDialogs*>(data)->answerMessage(dialog, response);
}

void LinuxDialogs::chooserResponded(void* chooser, int response, void* data) {
    static_cast<LinuxDialogs*>(data)->answerChooser(chooser, response);
}

// Escape, the close button of the window and the window manager answer with negative responses, which dismiss the message.
void LinuxDialogs::answerMessage(void* dialog, int response) {
    const auto taken = take(dialog);
    gtk.destroyWidget(dialog);
    if (!taken) {
        return;
    }
    if (response > 0) {
        bridge.button(taken->first, static_cast<std::size_t>(response));
        return;
    }
    bridge.dismissed(taken->first);
}

void LinuxDialogs::answerChooser(void* chooser, int response) {
    auto taken = take(chooser);
    if (!taken) {
        return;
    }
    const std::vector<std::string> files = response == kAccept ? readFiles(chooser) : std::vector<std::string>();
    gtk.destroyChooser(chooser);
    gtk.unref(chooser);
    auto& [call, dialog] = *taken;
    if (files.empty()) {
        bridge.dismissed(call);
        return;
    }

    if (dialog.request.method == DialogsRequest::Method::SaveFile) {
        writeFile(call, files.front(), std::move(dialog.request.bytes));
        return;
    }
    if (dialog.request.method == DialogsRequest::Method::OpenFolder) {
        bridge.folder(call, files.front());
        return;
    }

    std::vector<SystemDialogsBridge::File> picked;
    for (const std::string& file : files) {
        picked.push_back({.name = std::filesystem::path(file).filename().string(), .path = file});
    }
    bridge.files(call, picked);
}

std::optional<std::pair<std::uint64_t, LinuxDialogs::Shown>> LinuxDialogs::take(void* dialog) {
    for (auto entry = shown.begin(); entry != shown.end(); ++entry) {
        if (entry->second.dialog == dialog) {
            std::pair<std::uint64_t, Shown> taken{entry->first, std::move(entry->second)};
            shown.erase(entry);
            return taken;
        }
    }
    return std::nullopt;
}

// The chooser returns a list of paths that belong to the caller, which frees every path and the list.
std::vector<std::string> LinuxDialogs::readFiles(void* chooser) const {
    std::vector<std::string> files;
    List* list = gtk.getFilenames(chooser);
    for (List* node = list; node != nullptr; node = node->next) {
        files.emplace_back(static_cast<const char*>(node->data));
        gtk.freeMemory(node->data);
    }
    gtk.freeList(list);
    return files;
}

// The bytes may be many, so they are written on a thread of their own, which answers the dialog. The end of the plugin waits for it, so a file that the person saved is always whole.
void LinuxDialogs::writeFile(std::uint64_t call, const std::filesystem::path& path, std::vector<std::uint8_t> bytes) {
    // clang-format off
    std::erase_if(writes, [](const std::future<void>& write) {
        return write.wait_for(std::chrono::seconds::zero()) == std::future_status::ready;
    });
    writes.push_back(std::async(std::launch::async, [target = bridge, call, path, bytes = std::move(bytes)] {
        std::ofstream stream(path, std::ios::binary | std::ios::trunc);
        stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        stream.close();
        const std::string name = path.filename().string();
        if (!stream) {
            target.fail(call, "failed", std::format("The file \"{}\" could not be written.", name));
            return;
        }
        target.saved(call, {.name = name, .path = path.string()});
    }));
    // clang-format on
}

std::string LinuxDialogs::toPattern(std::string_view extension) {
    std::string pattern = "*.";
    for (const char character : extension) {
        const auto code = static_cast<unsigned char>(character);
        if (code < 128 && std::isalpha(code) != 0) {
            pattern += {'[', static_cast<char>(std::tolower(code)), static_cast<char>(std::toupper(code)), ']'};
        } else {
            pattern += character;
        }
    }
    return pattern;
}

} // namespace system_dialogs_plugin
