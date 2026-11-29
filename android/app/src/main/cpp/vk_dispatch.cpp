// Vulkan through function pointers (vk_dispatch.h). On Android the commands come from the system loader, or, when
// user/driver names one, from a custom driver (Turnip and the like) loaded through libadrenotools into a private copy of
// the system loader, which still provides the swapchain.
//
// user/driver: the name of a folder in <internal files>/drivers/ holding the driver's .so (custom drivers can't be loaded
// from shared storage). user/env.txt can set its options (TU_DEBUG=sysmem, ...).
// user/driver_trial is written before a custom driver starts and removed after 300 frames (vk::DriverTrialPassed): if it
// is still there at the next start, that start went wrong and the stock driver is used instead.
#include "vk_dispatch.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

#include <rex/logging.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif
#ifdef __ANDROID__
#include <adrenotools/driver.h>
#endif

PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr = nullptr;
#define VK_DISPATCH_DEFINE(name) PFN_##name name = nullptr;
VK_DISPATCH_GLOBAL(VK_DISPATCH_DEFINE)
VK_DISPATCH_INSTANCE(VK_DISPATCH_DEFINE)
VK_DISPATCH_DEVICE(VK_DISPATCH_DEFINE)
#undef VK_DISPATCH_DEFINE

namespace vk {
namespace {

std::string g_driver = "stock";
std::filesystem::path g_trial;

#ifdef __ANDROID__
// The app's native library folder: where libmain.so was loaded from (the hooks are packaged next to it).
std::string NativeLibraryDir() {
    Dl_info info{};
    if (!dladdr(reinterpret_cast<void*>(&NativeLibraryDir), &info) || !info.dli_fname) return {};
    return std::filesystem::path(info.dli_fname).parent_path().string() + "/";
}

void* OpenCustomDriver(const std::filesystem::path& user, const char* internal_dir) {
    namespace fs = std::filesystem;
    std::error_code ec;
    std::string name;
    if (std::ifstream f(user / "driver"); f) std::getline(f, name);
    while (!name.empty() && (name.back() == '\r' || name.back() == ' ')) name.pop_back();
    if (name.empty()) return nullptr;
    g_trial = user / "driver_trial";
    if (fs::exists(g_trial, ec)) {
        REXLOG_WARN("vulkan: custom driver '{}' skipped: the last start with it didn't get far (delete user/driver_trial to retry)", name);
        fs::remove(g_trial, ec);
        g_trial.clear();
        return nullptr;
    }
    const fs::path dir = fs::path(internal_dir) / "drivers" / name;
    std::string so;
    for (const auto& e : fs::directory_iterator(dir, ec))
        if (e.path().extension() == ".so") so = e.path().filename().string();
    if (so.empty()) {
        REXLOG_ERROR("vulkan: custom driver '{}': no .so in {}", name, dir.string());
        return nullptr;
    }
    const std::string hooks = NativeLibraryDir();
    const std::string driver_dir = dir.string() + "/";
    std::ofstream(g_trial) << name << "\n";
    void* handle = adrenotools_open_libvulkan(RTLD_NOW | RTLD_LOCAL, ADRENOTOOLS_DRIVER_CUSTOM, nullptr, hooks.c_str(),
                                              driver_dir.c_str(), so.c_str(), nullptr, nullptr);
    if (!handle) {
        REXLOG_ERROR("vulkan: custom driver '{}' ({}) failed to load (hooks in {})", name, so, hooks);
        fs::remove(g_trial, ec);
        g_trial.clear();
        return nullptr;
    }
    g_driver = name;
    REXLOG_INFO("vulkan: custom driver '{}' ({}) through libadrenotools", name, so);
    return handle;
}
#endif

}  // namespace

bool OpenVulkan(const char* user_dir, const char* internal_dir, const char* lib_dir) {
    (void)lib_dir;
    void* handle = nullptr;
#ifdef _WIN32
    (void)user_dir;
    (void)internal_dir;
    HMODULE m = LoadLibraryA("vulkan-1.dll");
    if (m) vkGetInstanceProcAddr = reinterpret_cast<PFN_vkGetInstanceProcAddr>(GetProcAddress(m, "vkGetInstanceProcAddr"));
#else
#ifdef __ANDROID__
    if (user_dir && internal_dir) handle = OpenCustomDriver(user_dir, internal_dir);
#endif
    if (!handle) handle = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
    if (!handle) handle = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
    if (handle) vkGetInstanceProcAddr = reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(handle, "vkGetInstanceProcAddr"));
#endif
    if (!vkGetInstanceProcAddr) {
        REXLOG_ERROR("vulkan: no loader");
        return false;
    }
#define VK_DISPATCH_LOAD(name) name = reinterpret_cast<PFN_##name>(vkGetInstanceProcAddr(nullptr, #name));
    VK_DISPATCH_GLOBAL(VK_DISPATCH_LOAD)
#undef VK_DISPATCH_LOAD
    return vkCreateInstance != nullptr;
}

void LoadInstance(VkInstance instance) {
#define VK_DISPATCH_LOAD(name) name = reinterpret_cast<PFN_##name>(vkGetInstanceProcAddr(instance, #name));
    VK_DISPATCH_INSTANCE(VK_DISPATCH_LOAD)
    VK_DISPATCH_DEVICE(VK_DISPATCH_LOAD)
#undef VK_DISPATCH_LOAD
}

bool LoadDevice(VkDevice device, bool core13) {
    // straight to the driver: no loader trampoline per call
#define VK_DISPATCH_LOAD(name) \
    if (auto p = reinterpret_cast<PFN_##name>(vkGetDeviceProcAddr(device, #name))) name = p;
    VK_DISPATCH_DEVICE(VK_DISPATCH_LOAD)
#undef VK_DISPATCH_LOAD
    if (!core13) {
        vkCmdBeginRendering = reinterpret_cast<PFN_vkCmdBeginRendering>(vkGetDeviceProcAddr(device, "vkCmdBeginRenderingKHR"));
        vkCmdEndRendering = reinterpret_cast<PFN_vkCmdEndRendering>(vkGetDeviceProcAddr(device, "vkCmdEndRenderingKHR"));
    }
    bool ok = true;
#define VK_DISPATCH_CHECK(name)                                  \
    if (!name) {                                                 \
        REXLOG_ERROR("vulkan: the driver lacks {}", #name);      \
        ok = false;                                              \
    }
    VK_DISPATCH_DEVICE(VK_DISPATCH_CHECK)
#undef VK_DISPATCH_CHECK
    return ok;
}

const char* DriverName() { return g_driver.c_str(); }

void DriverTrialPassed() {
    if (g_trial.empty()) return;
    std::error_code ec;
    std::filesystem::remove(g_trial, ec);
    g_trial.clear();
}

}  // namespace vk
