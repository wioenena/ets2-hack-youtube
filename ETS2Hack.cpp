#include <Windows.h>

#include <TlHelp32.h>
#include <print>
#include <string>
#include <vector>

int getPidByName(const WCHAR* name) {
  HANDLE hSnapProcess = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, NULL);
  if (hSnapProcess == INVALID_HANDLE_VALUE) return -1;

  PROCESSENTRY32 procEntry;
  procEntry.dwSize = sizeof(procEntry);

  if (Process32First(hSnapProcess, &procEntry)) {
    if (_wcsicmp(procEntry.szExeFile, name) == 0) {
      return procEntry.th32ProcessID;
    }

    do {
      if (_wcsicmp(procEntry.szExeFile, name) == 0) {
        return procEntry.th32ProcessID;
      }
    } while (Process32Next(hSnapProcess, &procEntry));
  }

  CloseHandle(hSnapProcess);

  return -1;
}

uintptr_t getModuleAddress(const int pid, const WCHAR* modName) {
  HANDLE hSnapMod =
      CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);

  MODULEENTRY32 modEntry;
  modEntry.dwSize = sizeof(modEntry);

  if (Module32First(hSnapMod, &modEntry)) {
    if (_wcsicmp(modEntry.szModule, modName) == 0)
      return reinterpret_cast<uintptr_t>(modEntry.modBaseAddr);

    do {
      if (_wcsicmp(modEntry.szModule, modName) == 0)
        return reinterpret_cast<uintptr_t>(modEntry.modBaseAddr);
    } while (Module32Next(hSnapMod, &modEntry));
  }

  return -1;
}

template <typename T>
bool readMemory(HANDLE hProcess, std::vector<uintptr_t> offsets,
                uintptr_t baseAddr, T& outValue) {
  uintptr_t currentAddress;

  if (!ReadProcessMemory(hProcess, reinterpret_cast<LPCVOID>(baseAddr),
                         &currentAddress, sizeof(currentAddress), nullptr))
    return false;

  auto last = offsets.back();

  for (size_t i = 0; i < offsets.size() - 1; ++i) {
    auto offset = offsets[i];

    uintptr_t nextAddr = currentAddress + offset;

    if (!ReadProcessMemory(hProcess, reinterpret_cast<LPCVOID>(nextAddr),
                           &currentAddress, sizeof(currentAddress), nullptr))
      return false;
  }

  if (!ReadProcessMemory(hProcess,
                         reinterpret_cast<LPCVOID>(currentAddress + last),
                         reinterpret_cast<LPVOID>(&outValue), sizeof(outValue),
                         nullptr))
    return false;

  return true;
}

template <typename T>
bool writeMemory(HANDLE hProcess, std::vector<uintptr_t> offsets,
                 uintptr_t baseAddress, T value) {
  uintptr_t currentAddress;

  if (!ReadProcessMemory(hProcess, reinterpret_cast<LPCVOID>(baseAddress),
                         &currentAddress, sizeof(currentAddress), nullptr))
    return false;

  for (size_t i = 0; i < offsets.size() - 1; ++i) {
    auto      offset   = offsets[i];
    uintptr_t nextAddr = currentAddress + offset;
    if (!ReadProcessMemory(hProcess, reinterpret_cast<LPCVOID>(nextAddr),
                           &currentAddress, sizeof(currentAddress), nullptr))
      return false;
  }

  WriteProcessMemory(hProcess,
                     reinterpret_cast<LPVOID>(currentAddress + offsets.back()),
                     reinterpret_cast<LPCVOID>(&value), sizeof(value), nullptr);

  return true;
}

int main() {
  auto pid = getPidByName(L"eurotrucks2.exe");

  if (pid < 0) {
    return EXIT_FAILURE;
  }

  auto moduleBase = getModuleAddress(pid, L"eurotrucks2.exe");

  if (moduleBase < 0) {
    return EXIT_FAILURE;
  }

  HANDLE hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);

  if (hProcess == nullptr) return EXIT_FAILURE;

  std::println("PID: {}, module base: {}", pid, moduleBase);

  uintptr_t moneyBaseAddr      = moduleBase + 0x02EE9310;
  uintptr_t experienceBaseAddr = moduleBase + 0x02EE9310;
  uintptr_t gasolineBaseAddr   = moduleBase + 0x02EE9310;
  uintptr_t engineBaseAddr     = moduleBase + 0x035504D0;

  bool engineIsActive = false;

  if (!readMemory(hProcess, { 0x20, 0x18, 0x0, 0x18, 0x154 }, engineBaseAddr,
                  engineIsActive)) {
    std::println("Motorun calisma bilgisi alinamadi.");
    return EXIT_FAILURE;
  }

  for (;;) {
    std::println("Motor durumu: {}", engineIsActive ? "aktif" : "pasif");

    if (!writeMemory(hProcess, { 0x10, 0x10 }, moneyBaseAddr, 10000000)) {
      std::println("Para hilesi yapilamadi. Sebep: Bellege yazilamadi");
      return EXIT_FAILURE;
    }

    if (!writeMemory(hProcess, { 0x72C }, experienceBaseAddr, 1000000)) {
      std::println("Tecrube hilesi yapilamadi: Sebep bellege yazilamadi");
      return EXIT_FAILURE;
    }

    if (!writeMemory(hProcess, { 0x18, 0x158, 0x0, 0x1B0 }, gasolineBaseAddr,
                     1.0f)) {
      std::println("Benzin hilesi yapilamadi: Sebep bellege yazilamadi");
      return EXIT_FAILURE;
    }

    Sleep(10000);

    if (!readMemory(hProcess, { 0x20, 0x18, 0x0, 0x18, 0x154 }, engineBaseAddr,
                    engineIsActive)) {
      std::println("Motorun calisma bilgisi alinamadi.");
      return EXIT_FAILURE;
    }
  }

  CloseHandle(hProcess);
}
