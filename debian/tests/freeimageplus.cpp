#include <FreeImagePlus.h>

#include <cstdio>
#include <cstring>

static int check(fipImage &img, FREE_IMAGE_COLOR_CHANNEL channel, int index) {
	uint32_t histo[256];
	uint32_t expected[256];
	memset(expected, 0, sizeof(expected));

	const unsigned width = img.getWidth();
	const unsigned height = img.getHeight();
	const unsigned bytespp = img.getBitsPerPixel() / 8;
	for (unsigned y = 0; y < height; y++) {
		const uint8_t *bits = img.getScanLine(y);
		for (unsigned x = 0; x < width; x++, bits += bytespp) {
			expected[bits[index]]++;
		}
	}

	if (!img.getHistogram(histo, channel)) {
		fprintf(stderr, "getHistogram(%d) failed\n", (int)channel);
		return 1;
	}
	if (memcmp(histo, expected, sizeof(histo)) != 0) {
		fprintf(stderr, "getHistogram(%d) differs from the pixel count\n", (int)channel);
		return 1;
	}
	return 0;
}

int main(int argc, char **argv) {
	if (argc != 2) {
		return 2;
	}

	fipImage img;
	if (!img.load(argv[1])) {
		fprintf(stderr, "cannot load %s\n", argv[1]);
		return 1;
	}
	if (!img.convertTo24Bits()) {
		fprintf(stderr, "convertTo24Bits failed\n");
		return 1;
	}
	printf("%s: %ux%u, %u bpp\n", argv[1], img.getWidth(), img.getHeight(), img.getBitsPerPixel());

	int failed = 0;
	failed |= check(img, FICC_RED, FI_RGBA_RED);
	failed |= check(img, FICC_GREEN, FI_RGBA_GREEN);
	failed |= check(img, FICC_BLUE, FI_RGBA_BLUE);

	uint32_t histo[256];
	uint64_t total = 0;
	if (!img.getHistogram(histo, FICC_BLACK)) {
		fprintf(stderr, "getHistogram(FICC_BLACK) failed\n");
		return 1;
	}
	for (unsigned i = 0; i < 256; i++) {
		total += histo[i];
	}
	if (total != (uint64_t)img.getWidth() * img.getHeight()) {
		fprintf(stderr, "FICC_BLACK histogram does not cover every pixel\n");
		failed = 1;
	}

	if (!failed) {
		printf("OK\n");
	}
	return failed;
}
