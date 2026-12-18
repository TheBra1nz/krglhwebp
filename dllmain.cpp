
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objidl.h>
#include <webp/encode.h>
#include <webp/decode.h>
#include <climits>
#include <cstddef>
#include <cstring>
#include <memory>
#include <vector>

#include "tp_stub.h"

// CMake exports the plain entry point names via the .def file, including on Win32.
#ifdef KRGLHWEBP_USE_DEF
#define EXPORT(hr) extern "C" hr __stdcall
#else
#define EXPORT(hr) extern "C" __declspec(dllexport) hr __stdcall
#endif

// Initial probe size, not a minimum file size: lossless WebP can be smaller.
static const tjs_int WEBP_HEADER_PROBE_SIZE = 30;
static const tjs_int WEBP_IDECODE_BUFFER_SZ = (1 << 16);

static const tjs_char *TVPReadWEBPHeader(IStream *src, std::vector<uint8_t> &data, WebPBitstreamFeatures *features)
{
	uint8_t input[WEBP_IDECODE_BUFFER_SZ];
	for (;;)
	{
		ULONG read = 0;
		ULONG request = data.empty() ? WEBP_HEADER_PROBE_SIZE : (ULONG)sizeof(input);
		if (FAILED(src->Read(input, request, &read)))
			return TJS_W("Error reading file");
		if (read == 0)
			return TJS_W("Not enough data in file");
		data.insert(data.end(), input, input + read);
		VP8StatusCode status = WebPGetFeatures(data.data(), data.size(), features);
		if (status == VP8_STATUS_OK)
			return NULL;
		if (status != VP8_STATUS_NOT_ENOUGH_DATA)
			return TJS_W("Invalid WebP image");
	}
}

void TVPLoadWEBP(void *formatdata, void *callbackdata, tTVPGraphicSizeCallback sizecallback, tTVPGraphicScanLineCallback scanlinecallback, tTVPMetaInfoPushCallback metainfopushcallback, IStream *src, tjs_int keyidx, tTVPGraphicLoadMode mode)
{
	WebPBitstreamFeatures features;
	std::vector<uint8_t> headerdata;
	const tjs_char *error = TVPReadWEBPHeader(src, headerdata, &features);
	if (error)
	{
		TVPThrowExceptionMessage(TJS_W("krglhwebp decode error: %1"), error);
		return;
	}

	const int width = features.width;
	const int height = features.height;
	const size_t rowbytes = size_t(width) * sizeof(tjs_uint32);
	const bool grayscale = mode == glmGrayscale || mode == glmPalettized;
	WEBP_CSP_MODE colorspace = MODE_BGRA;
#ifdef KRGLHWEBP_HAS_RGBA
	// The WIN variant can also request GPU-native RGBA.
	if (mode == glmNormalRGBA)
		colorspace = MODE_RGBA;
#endif
	sizecallback(callbackdata, static_cast<tjs_uint>(width), static_cast<tjs_uint>(height));

	// WIN bitmaps have a signed pitch. Keep the pointer difference wide until
	// we know it fits libwebp's int stride. Mask loads reuse a single row.
	uint8_t *output = nullptr;
	int stride = 0;
	size_t capacity = 0;
	if (!grayscale)
	{
		auto first = static_cast<uint8_t *>(scanlinecallback(callbackdata, 0));
		if (!first) return;
		std::ptrdiff_t pitch = static_cast<std::ptrdiff_t>(rowbytes);
		if (height > 1)
		{
			auto next = static_cast<uint8_t *>(scanlinecallback(callbackdata, 1));
			if (!next) return;
			pitch = next - first;
		}
		if (pitch >= -INT_MAX && pitch <= INT_MAX && pitch != 0)
		{
			const size_t step = static_cast<size_t>(pitch < 0 ? -pitch : pitch);
			if (step >= rowbytes && size_t(height - 1) <= (SIZE_MAX - rowbytes) / step)
			{
				output = first;
				stride = static_cast<int>(pitch);
				capacity = step * size_t(height - 1) + rowbytes;
			}
		}
	}

	// A null output lets libwebp own the temporary buffer until WebPIDelete.
	std::unique_ptr<WebPIDecoder, decltype(&WebPIDelete)> decoder(
		WebPINewRGB(colorspace, output, capacity, stride), WebPIDelete);
	if (!decoder)
	{
		TVPThrowExceptionMessage(TJS_W("Could not allocate WebP decoder"));
		return;
	}
	// The header probe may already contain a complete tiny image.
	VP8StatusCode status = WebPIAppend(decoder.get(), headerdata.data(), headerdata.size());
	uint8_t input[WEBP_IDECODE_BUFFER_SZ];
	while (status == VP8_STATUS_SUSPENDED)
	{
		ULONG read = 0;
		if (FAILED(src->Read(input, WEBP_IDECODE_BUFFER_SZ, &read)))
		{
			error = TJS_W("Error reading file");
			break;
		}
		if (0 == read)
		{
			error = TJS_W("Not enough data in file");
			break;
		}
		status = WebPIAppend(decoder.get(), input, read);
	}
	if (error == NULL && status != VP8_STATUS_OK)
	{
		switch(status)
		{
			case VP8_STATUS_OUT_OF_MEMORY:
				error = TJS_W("Out of memory");
				break;
			case VP8_STATUS_INVALID_PARAM:
				error = TJS_W("Invalid parameter");
				break;
			case VP8_STATUS_BITSTREAM_ERROR:
				error = TJS_W("Bitstream error");
				break;
			case VP8_STATUS_UNSUPPORTED_FEATURE:
				error = TJS_W("Unsupported feature");
				break;
			case VP8_STATUS_USER_ABORT:
				error = TJS_W("User abort");
				break;
			case VP8_STATUS_NOT_ENOUGH_DATA:
				error = TJS_W("Not enough data");
				break;
			default:
				error = TJS_W("Unknown error");
				break;
		}
	}
	if (error)
	{
		TVPThrowExceptionMessage(TJS_W("krglhwebp decode error: %1"), error);
		return;
	}

	const uint8_t *pixels = WebPIDecGetRGB(decoder.get(), nullptr, nullptr, nullptr, &stride);
	if (!pixels)
	{
		TVPThrowExceptionMessage(TJS_W("Missing WebP output buffer"));
		return;
	}
	for (int y = 0; y < height; ++y)
	{
		void *scanline = scanlinecallback(callbackdata, y);
		if (!scanline) break;
		if (!output)
		{
			const uint8_t *row = pixels + std::ptrdiff_t(y) * stride;
			if (grayscale)
				TVPBLConvert32BitTo8Bit(static_cast<tjs_uint8 *>(scanline),
					reinterpret_cast<const tjs_uint32 *>(row), width);
			else
				memcpy(scanline, row, rowbytes);
		}
		scanlinecallback(callbackdata, -1);
	}
}

void TVPLoadHeaderWEBP(void *formatdata, IStream *src, iTJSDispatch2 **dic)
{
	std::vector<uint8_t> data;
	WebPDecoderConfig config;
	if (WebPInitDecoderConfig(&config) == 0)
	{
		TVPThrowExceptionMessage(TJS_W("Error initializing decoder"));
		return;
	}
	const tjs_char *error = TVPReadWEBPHeader(src, data, &config.input);
	if (error != NULL)
	{
		TVPThrowExceptionMessage(error);
		return;
	}

	*dic = TJSCreateDictionaryObject();
	tTJSVariant val((tjs_int32)config.input.width);
	(*dic)->PropSet(TJS_MEMBERENSURE, TJS_W("width"), 0, &val, (*dic));
	val = tTJSVariant((tjs_int32)config.input.height);
	(*dic)->PropSet(TJS_MEMBERENSURE, TJS_W("height"), 0, &val, (*dic));
	val = tTJSVariant(config.input.has_alpha ? 32 : 24);
	(*dic)->PropSet(TJS_MEMBERENSURE, TJS_W("bpp"), 0, &val, (*dic));
	val = tTJSVariant(config.input.has_alpha ? 1 : 0);
	(*dic)->PropSet(TJS_MEMBERENSURE, TJS_W("has_alpha"), 0, &val, (*dic));
	val = tTJSVariant(config.input.has_animation ? 1 : 0);
	(*dic)->PropSet(TJS_MEMBERENSURE, TJS_W("has_animation"), 0, &val, (*dic));
	val = tTJSVariant(config.input.format);
	(*dic)->PropSet(TJS_MEMBERENSURE, TJS_W("format"), 0, &val, (*dic));
}

bool TVPAcceptSaveAsWebP(void *formatdata, const ttstr &type, iTJSDispatch2 **dic)
{
	if (type.StartsWith(TJS_W("webp")) || (type == TJS_W(".webp")))
		return true;
	return false;
}

static int WebPIStreamWrite(const uint8_t *data, size_t data_size, const WebPPicture *pic)
{
	if (data_size > ULONG_MAX) return 0;
	ULONG bytes_written = 0;
	auto stream = static_cast<IStream *>(pic->custom_ptr);
	return SUCCEEDED(stream->Write(data, static_cast<ULONG>(data_size), &bytes_written))
		&& bytes_written == data_size;
}

#define WEBP_OPTION(parameter, casttype, access_method) \
	else if (value == TJS_W(#parameter)) \
	{ \
		opt_->parameter = (casttype)param[2]->access_method(); \
	}

void TVPSaveAsWebP(void *formatdata, void *callbackdata, IStream *dst, const ttstr &mode, tjs_uint width, tjs_uint height, tTVPGraphicSaveScanLineCallback scanlinecallback, iTJSDispatch2 *meta)
{
	if (!width || !height || width > WEBP_MAX_DIMENSION || height > WEBP_MAX_DIMENSION)
	{
		TVPThrowExceptionMessage(TJS_W("Invalid WebP image dimensions"));
		return;
	}
	WebPConfig config;
	if (!WebPConfigPreset(&config, WEBP_PRESET_DRAWING, 100))
	{
		TVPThrowExceptionMessage(TJS_W("Unable to set WebP config preset"));
		return;
	}
	if (meta)
	{
		// Set properties using EnumCallback
		struct MetaDictionaryEnumCallback : public tTJSDispatch
		{
			WebPConfig *opt_;
			MetaDictionaryEnumCallback(WebPConfig *opt) : opt_(opt) {}
			tjs_error TJS_INTF_METHOD FuncCall(tjs_uint32 flag, const tjs_char *membername, tjs_uint32 *hint, tTJSVariant *result, tjs_int numparams, tTJSVariant **param, iTJSDispatch2 *objthis) override
			{ // called from tTJSCustomObject::EnumMembers
				if (numparams < 3)
				{
					return TJS_E_BADPARAMCOUNT;
				}
				const tjs_int flags = static_cast<tjs_int>(*param[1]);
				if (flags & TJS_HIDDENMEMBER)
				{
					if (result)
					{
						*result = (tjs_int)1;
					}
					return TJS_S_OK;
				}
				// push items
				ttstr value = *param[0];
				if (0)
				{
				}
				WEBP_OPTION(lossless, int, AsInteger)
				WEBP_OPTION(quality, float, AsReal)
				WEBP_OPTION(method, int, AsInteger)
				WEBP_OPTION(image_hint, WebPImageHint, AsInteger)
				WEBP_OPTION(target_size, int, AsInteger)
				WEBP_OPTION(target_PSNR, float, AsReal)
				WEBP_OPTION(segments, int, AsInteger)
				WEBP_OPTION(sns_strength, int, AsInteger)
				WEBP_OPTION(filter_strength, int, AsInteger)
				WEBP_OPTION(filter_sharpness, int, AsInteger)
				WEBP_OPTION(filter_type, int, AsInteger)
				WEBP_OPTION(autofilter, int, AsInteger)
				WEBP_OPTION(alpha_compression, int, AsInteger)
				WEBP_OPTION(alpha_filtering, int, AsInteger)
				WEBP_OPTION(alpha_quality, int, AsInteger)
				WEBP_OPTION(pass, int, AsInteger)
				WEBP_OPTION(show_compressed, int, AsInteger)
				WEBP_OPTION(preprocessing, int, AsInteger)
				WEBP_OPTION(partitions, int, AsInteger)
				WEBP_OPTION(partition_limit, int, AsInteger)
				WEBP_OPTION(emulate_jpeg_size, int, AsInteger)
				WEBP_OPTION(thread_level, int, AsInteger)
				WEBP_OPTION(low_memory, int, AsInteger)
				WEBP_OPTION(near_lossless, int, AsInteger)
				WEBP_OPTION(exact, int, AsInteger)
				WEBP_OPTION(use_delta_palette, int, AsInteger)
				WEBP_OPTION(use_sharp_yuv, int, AsInteger)

				if (result)
				{
					*result = (tjs_int)1;
				}
				return TJS_S_OK;
			}
		};
		// The stub balances its plugin reference count in Release().
		auto release = [](tTJSDispatch *obj) { obj->Release(); };
		std::unique_ptr<tTJSDispatch, decltype(release)> callback(
			new MetaDictionaryEnumCallback(&config), release);
		tTJSVariantClosure clo(callback.get(), nullptr);
		if (TJS_FAILED(meta->EnumMembers(TJS_IGNOREPROP, &clo, meta)))
		{
			TVPThrowExceptionMessage(TJS_W("Could not read WebP options"));
			return;
		}
	}
	if (!WebPValidateConfig(&config))
	{
		TVPThrowExceptionMessage(TJS_W("WebP encoding config is invalid"));
		return;
	}

	const size_t stride = size_t(width) * sizeof(tjs_uint32);
	std::unique_ptr<uint8_t[]> data(new uint8_t[stride * height]);
	for (tjs_uint y = 0; y < height; ++y)
	{
		const void *row = scanlinecallback(callbackdata, static_cast<tjs_int>(y));
		if (!row)
		{
			TVPThrowExceptionMessage(TJS_W("Missing WebP input scanline"));
			return;
		}
		memcpy(data.get() + y * stride, row, stride);
	}
	WebPPicture pic;
	if (!WebPPictureInit(&pic))
	{
		TVPThrowExceptionMessage(TJS_W("Could not initialize WebP picture"));
		return;
	}
	pic.width = static_cast<int>(width);
	pic.height = static_cast<int>(height);
	// Keep lossless pixels in ARGB instead of converting through YUV420.
	pic.use_argb = config.lossless;
	if (!WebPPictureImportBGRA(&pic, data.get(), static_cast<int>(stride)))
	{
		WebPPictureFree(&pic);
		TVPThrowExceptionMessage(TJS_W("Could not import image to WebP picture"));
		return;
	}
	data.reset();
	pic.writer = WebPIStreamWrite;
	pic.custom_ptr = (void *)dst;
	int ok = WebPEncode(&config, &pic);
	WebPPictureFree(&pic);
	if (!ok)
	{
		TVPThrowExceptionMessage(TJS_W("WebP encoding error: %1"), ttstr(pic.error_code));
	}
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved)
{
	return TRUE;
}

static tjs_int GlobalRefCountAtInit = 0;
EXPORT(HRESULT) V2Link(iTVPFunctionExporter *exporter)
{
	if (!exporter || !TVPInitImportStub(exporter))
		return E_FAIL;

	TVPRegisterGraphicLoadingHandler(ttstr(TJS_W(".webp")), TVPLoadWEBP, TVPLoadHeaderWEBP, TVPSaveAsWebP, TVPAcceptSaveAsWebP, NULL);

	GlobalRefCountAtInit = TVPPluginGlobalRefCount;
	return S_OK;
}

EXPORT(HRESULT) V2Unlink()
{
	if (TVPPluginGlobalRefCount > GlobalRefCountAtInit)
		return E_FAIL;

	TVPUnregisterGraphicLoadingHandler(ttstr(TJS_W(".webp")), TVPLoadWEBP, TVPLoadHeaderWEBP, TVPSaveAsWebP, TVPAcceptSaveAsWebP, NULL);

	TVPUninitImportStub();
	return S_OK;
}
