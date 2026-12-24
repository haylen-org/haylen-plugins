#pragma once

#include <functional>

#include <windows.h>

#include <shobjidl.h>
#include <wrl/implements.h>

namespace system_dialogs_plugin {

// The events of a file dialog, which tell once the dialog opened, since a dialog that is not open yet cannot close.
class WindowsDialogEvents final : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>, IFileDialogEvents> {
  public:
    explicit WindowsDialogEvents(std::function<void()> listener);

    IFACEMETHODIMP OnFileOk(IFileDialog* dialog) override;
    IFACEMETHODIMP OnFolderChanging(IFileDialog* dialog, IShellItem* folder) override;
    // The dialog enters its first folder as it opens.
    IFACEMETHODIMP OnFolderChange(IFileDialog* dialog) override;
    IFACEMETHODIMP OnSelectionChange(IFileDialog* dialog) override;
    IFACEMETHODIMP OnShareViolation(IFileDialog* dialog, IShellItem* item, FDE_SHAREVIOLATION_RESPONSE* response) override;
    IFACEMETHODIMP OnTypeChange(IFileDialog* dialog) override;
    IFACEMETHODIMP OnOverwrite(IFileDialog* dialog, IShellItem* item, FDE_OVERWRITE_RESPONSE* response) override;

  private:
    std::function<void()> opened;
};

} // namespace system_dialogs_plugin
