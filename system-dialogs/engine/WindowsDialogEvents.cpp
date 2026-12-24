#include "WindowsDialogEvents.hpp"

#include <utility>

namespace system_dialogs_plugin {

WindowsDialogEvents::WindowsDialogEvents(std::function<void()> listener) : opened(std::move(listener)) {}

IFACEMETHODIMP WindowsDialogEvents::OnFileOk(IFileDialog*) {
    return S_OK;
}

IFACEMETHODIMP WindowsDialogEvents::OnFolderChanging(IFileDialog*, IShellItem*) {
    return S_OK;
}

IFACEMETHODIMP WindowsDialogEvents::OnFolderChange(IFileDialog*) {
    opened();
    return S_OK;
}

IFACEMETHODIMP WindowsDialogEvents::OnSelectionChange(IFileDialog*) {
    return S_OK;
}

IFACEMETHODIMP WindowsDialogEvents::OnShareViolation(IFileDialog*, IShellItem*, FDE_SHAREVIOLATION_RESPONSE*) {
    return E_NOTIMPL;
}

IFACEMETHODIMP WindowsDialogEvents::OnTypeChange(IFileDialog*) {
    return S_OK;
}

IFACEMETHODIMP WindowsDialogEvents::OnOverwrite(IFileDialog*, IShellItem*, FDE_OVERWRITE_RESPONSE*) {
    return E_NOTIMPL;
}

} // namespace system_dialogs_plugin
