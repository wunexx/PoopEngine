#pragma once

#include <vector>

struct GridRect {
	int x = 0;
	int y = 0;
	int w = 0;
	int h = 0;
	int key = 0;
};

template <typename KeyFn>
std::vector<GridRect> MeshRects(int width, int height, KeyFn keyAt) {
	std::vector<GridRect> rects;
	std::vector<bool> used((size_t)width * height, false);

	auto isFree = [&](int x, int y, int key) {
		return !used[(size_t)y * width + x] && keyAt(x, y) == key;
	};

	for (int y = 0; y < height; y++) {
		for (int x = 0; x < width; x++) {
			int key = keyAt(x, y);
			if (key == 0 || used[(size_t)y * width + x]) continue;

			int w = 1;
			while (x + w < width && isFree(x + w, y, key)) w++;

			int h = 1;
			while (y + h < height) {
				bool rowOk = true;
				for (int i = 0; i < w; i++) {
					if (!isFree(x + i, y + h, key)) {
						rowOk = false;
						break;
					}
				}
				if (!rowOk) break;
				h++;
			}

			for (int ry = y; ry < y + h; ry++) {
				for (int rx = x; rx < x + w; rx++) {
					used[(size_t)ry * width + rx] = true;
				}
			}

			rects.push_back({ x, y, w, h, key });
		}
	}

	return rects;
}
