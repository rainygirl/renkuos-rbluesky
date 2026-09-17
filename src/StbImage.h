#ifndef RBLUESKY_STB_IMAGE_H
#define RBLUESKY_STB_IMAGE_H

#include <string>

class BBitmap;

// Decodes JPEG, PNG or GIF (first frame) into a B_RGBA32 bitmap, or NULL.
BBitmap* DecodeWithStb(const std::string& data);

#endif
