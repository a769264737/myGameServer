#include "net/proactor/proactor_factory.h"

#ifdef _WIN32
#include "net/proactor/windows_iocp_proactor.h"
#else
#include "net/proactor/linux_proactor.h"
#endif

std::unique_ptr<IProactor> CreatePlatformProactor() {
#ifdef _WIN32
    return std::unique_ptr<IProactor>(new WindowsIocpProactor());
#else
    return std::unique_ptr<IProactor>(new LinuxProactor());
#endif
}
