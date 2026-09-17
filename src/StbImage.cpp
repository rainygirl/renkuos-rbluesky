// JPEG/PNG/GIF decoding without the Translation Kit, for systems that ship
// no image translators (minimal arm64 images carry only STXTTranslator).
#include "StbImage.h"

#include <Bitmap.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_ONLY_GIF
#define STBI_NO_STDIO
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "thirdparty/stb_image.h"
#pragma GCC diagnostic pop


BBitmap*
DecodeWithStb(const std::string& data)
{
	int width, height, channels;
	unsigned char* pixels = stbi_load_from_memory(
		(const unsigned char*)data.data(), (int)data.size(), &width, &height,
		&channels, 4);
	if (pixels == nullptr)
		return nullptr;

	BBitmap* bitmap = new BBitmap(BRect(0, 0, width - 1, height - 1), B_RGBA32);
	if (bitmap->InitCheck() != B_OK) {
		delete bitmap;
		stbi_image_free(pixels);
		return nullptr;
	}
	// stb gives RGBA; B_RGBA32 is stored as BGRA.
	uint8* bits = (uint8*)bitmap->Bits();
	int32 bpr = bitmap->BytesPerRow();
	for (int y = 0; y < height; y++) {
		const unsigned char* in = pixels + y * width * 4;
		uint8* out = bits + y * bpr;
		for (int x = 0; x < width; x++) {
			out[x * 4] = in[x * 4 + 2];
			out[x * 4 + 1] = in[x * 4 + 1];
			out[x * 4 + 2] = in[x * 4];
			out[x * 4 + 3] = in[x * 4 + 3];
		}
	}
	stbi_image_free(pixels);
	return bitmap;
}
