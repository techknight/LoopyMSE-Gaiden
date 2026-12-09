#include "subprocess.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#endif

namespace Subprocess
{

struct Reader
{
	FILE* out = nullptr;
#ifdef _WIN32
	HANDLE process = nullptr;
#endif
};

FILE* output(Reader* reader)
{
	return reader ? reader->out : nullptr;
}

#ifdef _WIN32

namespace
{

std::wstring widen(const std::string& s)
{
	if (s.empty()) return {};
	int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
	std::wstring w(n, L'\0');
	MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
	return w;
}

// One argument, quoted so that the C runtime reads it back unchanged
std::wstring quote(const std::wstring& arg)
{
	if (!arg.empty() && arg.find_first_of(L" \t\n\v\"") == std::wstring::npos) return arg;
	std::wstring out = L"\"";
	size_t backslashes = 0;
	for (wchar_t c : arg)
	{
		if (c == L'\\')
		{
			backslashes++;
			continue;
		}
		out.append(c == L'"' ? backslashes * 2 + 1 : backslashes, L'\\');
		backslashes = 0;
		out += c;
	}
	out.append(backslashes * 2, L'\\');
	out += L'"';
	return out;
}

}  // namespace

Reader* start_reader(const std::vector<std::string>& args, std::string& error)
{
	std::wstring cmd;
	for (const std::string& arg : args)
	{
		if (!cmd.empty()) cmd += L' ';
		cmd += quote(widen(arg));
	}

	SECURITY_ATTRIBUTES inherit = {sizeof inherit, nullptr, TRUE};
	HANDLE read_end = nullptr, write_end = nullptr;
	if (!CreatePipe(&read_end, &write_end, &inherit, 1 << 20))
	{
		error = "cannot create a pipe for " + args[0];
		return nullptr;
	}
	SetHandleInformation(read_end, HANDLE_FLAG_INHERIT, 0);
	HANDLE no_input =
		CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, 0, nullptr);

	STARTUPINFOW startup = {};
	startup.cb = sizeof startup;
	startup.dwFlags = STARTF_USESTDHANDLES;
	startup.hStdInput = no_input;
	startup.hStdOutput = write_end;
	startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
	PROCESS_INFORMATION info = {};
	BOOL started = CreateProcessW(
		nullptr, cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &info
	);
	CloseHandle(write_end);
	if (no_input != INVALID_HANDLE_VALUE) CloseHandle(no_input);
	if (!started)
	{
		CloseHandle(read_end);
		error = "cannot start " + args[0];
		return nullptr;
	}
	CloseHandle(info.hThread);

	int fd = _open_osfhandle((intptr_t)read_end, _O_RDONLY | _O_BINARY);
	FILE* out = fd >= 0 ? _fdopen(fd, "rb") : nullptr;
	if (!out)
	{
		if (fd >= 0)
			_close(fd);
		else
			CloseHandle(read_end);
		TerminateProcess(info.hProcess, 1);
		CloseHandle(info.hProcess);
		error = "cannot read from " + args[0];
		return nullptr;
	}
	Reader* reader = new Reader;
	reader->out = out;
	reader->process = info.hProcess;
	return reader;
}

void stop(Reader* reader)
{
	if (!reader) return;
	fclose(reader->out);
	if (WaitForSingleObject(reader->process, 5000) == WAIT_TIMEOUT) TerminateProcess(reader->process, 1);
	CloseHandle(reader->process);
	delete reader;
}

#else

namespace
{

// One argument, quoted for sh
std::string quote(const std::string& arg)
{
	std::string out = "'";
	for (char c : arg)
	{
		if (c == '\'')
			out += "'\\''";
		else
			out += c;
	}
	return out + "'";
}

}  // namespace

Reader* start_reader(const std::vector<std::string>& args, std::string& error)
{
	std::string cmd;
	for (const std::string& arg : args)
	{
		if (!cmd.empty()) cmd += ' ';
		cmd += quote(arg);
	}
	cmd += " </dev/null";
	FILE* out = popen(cmd.c_str(), "r");
	if (!out)
	{
		error = "cannot start " + args[0];
		return nullptr;
	}
	Reader* reader = new Reader;
	reader->out = out;
	return reader;
}

void stop(Reader* reader)
{
	if (!reader) return;
	pclose(reader->out);
	delete reader;
}

#endif

}  // namespace Subprocess
