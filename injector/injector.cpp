#define _SILENCE_ALL_CXX17_DEPRECATION_WARNINGS
#include <Windows.h>
#include <iostream>
#include <tlhelp32.h>
#include <string>
#include <codecvt>

DWORD GetProcessId(const wchar_t* processName)
{
	HANDLE hProcessSnap;
	PROCESSENTRY32W pe32;

	hProcessSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	if (hProcessSnap == INVALID_HANDLE_VALUE)
	{
		std::cerr << "CreateToolhelp32Snapshot failed. GetLastError = " << GetLastError() << std::endl;
		return 0;
	}
	int processId = 0;
	pe32.dwSize = sizeof(PROCESSENTRY32W);

	if (Process32FirstW(hProcessSnap, &pe32))
	{
		do {
			if (_wcsicmp(pe32.szExeFile, processName) == 0)
			{
				processId = pe32.th32ProcessID;
				break;
			}
		} while (Process32NextW(hProcessSnap, &pe32));
	}
	return processId;
}

int main()
{
	std::string processName;
	std::string dllPath;
	
	std::cout << "Please enter the process name: ";
	std::cin >> processName;

	std::cout << "\nPlease enter the DLL path: ";
	std::cin >> dllPath;
	std::cout << std::endl;
	std::wstring_convert<std::codecvt_utf8<wchar_t>>converter;
	std::wstring wstr = converter.from_bytes(processName);

	const wchar_t* wProcessName = wstr.c_str();

	DWORD pid = GetProcessId(wProcessName);

	if (pid == 0)
	{
		std::cerr << "Process Not found. " << std::endl;
		return 1;
	}

	HANDLE hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);

	if (hProcess == INVALID_HANDLE_VALUE)
	{
		std::cerr << "OpenProcess failed. GetLastError = " << GetLastError() << std::endl;
		return 1;
	}

	size_t dllLength = strlen(dllPath.c_str()) + 1;

	LPVOID alloc = VirtualAllocEx(hProcess, nullptr, dllLength, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
	if (alloc == NULL)
	{
		std::cerr << "VirtualAllocEx failed. GetLastError = " << GetLastError() << std::endl;
		CloseHandle(hProcess);
		return 1;
	}

	if (!WriteProcessMemory(hProcess, alloc, (LPVOID)dllPath.c_str(), dllLength, nullptr)) {
		std::cerr << "WriteProcessMemory failed. GetLastError = " << GetLastError() << std::endl;
		VirtualFreeEx(hProcess, alloc, 0, MEM_RELEASE);
		CloseHandle(hProcess);
		return 1;
	}

	PTHREAD_START_ROUTINE pLoadLibrary = (PTHREAD_START_ROUTINE)GetProcAddress(GetModuleHandleA("kernel32.dll"), "LoadLibraryA");
	if (!pLoadLibrary)
	{
		std::cerr << "GetProcAddress failed. GetLastError = " << GetLastError() << std::endl;
		VirtualFreeEx(hProcess, alloc, 0, MEM_RELEASE);
		CloseHandle(hProcess);
		return 1;
	}


	HANDLE rThread = CreateRemoteThread(hProcess, NULL, 0, pLoadLibrary, alloc, 0, nullptr);
	if (!rThread)
	{
		std::cerr << "CreateRemoteThread failed. GetLastError = " << GetLastError() << std::endl;
		VirtualFreeEx(hProcess, alloc, 0, MEM_RELEASE);
		CloseHandle(hProcess);
		return 1;
	}

	std::cout << "Injected." << std::endl;

	WaitForSingleObject(rThread, INFINITE);
	CloseHandle(rThread);
	VirtualFreeEx(hProcess, alloc, 0, MEM_RELEASE);
	CloseHandle(hProcess);
}