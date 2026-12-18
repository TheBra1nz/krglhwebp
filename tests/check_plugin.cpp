// Exercise the WIN plugin ABI from a process built for the same architecture.
#include "tp_stub.h"
#include <shlwapi.h>
#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace {
void check(bool ok, const char *message)
{
	if (!ok) {
		std::fprintf(stderr, "krglhwebp check failed: %s\n", message);
		std::exit(1);
	}
}

// Only the extension string and handler registration are needed for a normal load.
void STDCALL makeString(ttstr *, const tjs_char *value)
{
	check(std::wstring_view(value) == L".webp", "extension");
}
void STDCALL freeString(ttstr *) {}

tTVPGraphicLoadingHandlerForPlugin loader = nullptr;

template<bool linking>
void STDCALL setHandler(const ttstr &, tTVPGraphicLoadingHandlerForPlugin load,
	tTVPGraphicHeaderLoadingHandlerForPlugin header, tTVPGraphicSaveHandlerForPlugin save,
	tTVPGraphicAcceptSaveHandler accept, void *format)
{
	check(load && header && save && accept && !format, "handler set");
	check(linking ? !loader : loader == load, "registration order");
	loader = linking ? load : nullptr;
}

struct Host : iTVPFunctionExporter {
	bool TJS_INTF_METHOD QueryFunctions(const tjs_char **, void **, tjs_uint) override
	{
		return false;
	}

	bool TJS_INTF_METHOD QueryFunctionsByNarrowString(const char **names, void **out, tjs_uint count) override
	{
		for (tjs_uint i = 0; i < count; ++i) {
			std::string_view name(names[i]);
			if (name == "tTJSString::tTJSString(const tjs_char *)")
				out[i] = reinterpret_cast<void *>(&makeString);
			else if (name == "tTJSString::~ tTJSString()")
				out[i] = reinterpret_cast<void *>(&freeString);
			else if (name.find("void ::TVPRegisterGraphicLoadingHandler(") == 0)
				out[i] = reinterpret_cast<void *>(&setHandler<true>);
			else if (name.find("void ::TVPUnregisterGraphicLoadingHandler(") == 0)
				out[i] = reinterpret_cast<void *>(&setHandler<false>);
			else
				check(false, names[i]);
		}
		return true;
	}
};

constexpr int width = 33, height = 22;
tjs_uint32 pixels[width * height];
int rows = 0;

void sizeCallback(void *, tjs_uint w, tjs_uint h)
{
	check(w == width && h == height, "image dimensions");
	for (auto &pixel : pixels) pixel = 0xffffffff;
}

void *scanline(void *, tjs_int y)
{
	if (y == -1) {
		++rows;
		return nullptr;
	}
	check(y >= 0 && y < height, "scanline index");
	return pixels + y * width;
}
} // namespace

int main(int argc, char **argv)
{
	check(argc == 3, "expected DLL and WebP paths");
	HMODULE dll = LoadLibraryA(argv[1]);
	check(dll != nullptr, "LoadLibrary");
	auto link = reinterpret_cast<HRESULT (WINAPI *)(iTVPFunctionExporter *)>(GetProcAddress(dll, "V2Link"));
	auto unlink = reinterpret_cast<HRESULT (WINAPI *)()>(GetProcAddress(dll, "V2Unlink"));
	check(link && unlink, "plain V2Link and V2Unlink exports");

	Host host;
	check(link(&host) == S_OK && loader, "V2Link");
	IStream *stream = nullptr;
	check(SUCCEEDED(SHCreateStreamOnFileA(argv[2], STGM_READ, &stream)), "open WebP fixture");
	loader(nullptr, nullptr, sizeCallback, scanline, nullptr, stream, -1, glmNormal);
	stream->Release();
	check(rows == height, "decoded scanline count");
	for (auto pixel : pixels) check((pixel >> 24) == 0, "transparent alpha");

	check(unlink() == S_OK && !loader, "V2Unlink");
	check(FreeLibrary(dll) != 0, "FreeLibrary");
}
