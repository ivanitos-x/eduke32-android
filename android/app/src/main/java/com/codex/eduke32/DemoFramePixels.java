package com.codex.eduke32;

import java.nio.ByteBuffer;

/** Packs the exact-size bottom-up RGBA capture into the encoder's YUV420 planes. */
final class DemoFramePixels {
    static final class Plane {
        private final ByteBuffer bytes;
        private final int offset, rowStride, pixelStride;

        Plane(ByteBuffer bytes, int rowStride, int pixelStride) {
            this.bytes = bytes;
            offset = bytes.position();
            this.rowStride = rowStride;
            this.pixelStride = pixelStride;
        }

        void set(int x, int y, int value) {
            bytes.put(offset + y * rowStride + x * pixelStride, (byte) value);
        }
    }

    static void requireExactSize(int sourceWidth, int sourceHeight, int width, int height) {
        if (sourceWidth != width || sourceHeight != height)
            throw new IllegalArgumentException("Capture " + sourceWidth + "x" + sourceHeight
                    + " does not match the encoder " + width + "x" + height);
    }

    static void pack(ByteBuffer rgba, int width, int height, Plane luma, Plane u, Plane v) {
        for (int y = 0; y < height; ++y) {
            int row = (height - 1 - y) * width;
            for (int x = 0; x < width; ++x) {
                int pixel = 4 * (row + x);
                int red = rgba.get(pixel) & 255;
                int green = rgba.get(pixel + 1) & 255;
                int blue = rgba.get(pixel + 2) & 255;
                luma.set(x, y, 16 + ((66 * red + 129 * green + 25 * blue + 128) >> 8));
                if (((x | y) & 1) == 0) {
                    u.set(x / 2, y / 2, 128 + ((-38 * red - 74 * green + 112 * blue + 128) >> 8));
                    v.set(x / 2, y / 2, 128 + ((112 * red - 94 * green - 18 * blue + 128) >> 8));
                }
            }
        }
    }
}
