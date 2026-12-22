package com.codex.eduke32;

import java.nio.ByteBuffer;

final class DemoFramePixelsTest {
    private static final int WIDTH = 160, HEIGHT = 90, CHROMA_ROW = WIDTH + 5;

    private static void rgb(ByteBuffer frame, int width, int height, int x, int y, int color) {
        int pos = 4 * ((height - 1 - y) * width + x);
        frame.put(pos, (byte) (color >> 16));
        frame.put(pos + 1, (byte) (color >> 8));
        frame.put(pos + 2, (byte) color);
    }

    private static void expect(ByteBuffer image, int offset, int expected, String tag) {
        int actual = image.get(offset) & 255;
        if (actual != expected) throw new AssertionError(tag + ": expected " + expected + ", got " + actual);
    }

    private static void packExact() {
        int sourceWidth = WIDTH, sourceHeight = HEIGHT;
        ByteBuffer source = ByteBuffer.allocate(sourceWidth * sourceHeight * 4);
        for (int y = sourceHeight - 6; y < sourceHeight - 1; ++y)
            for (int x = 0; x < 6; ++x)
                rgb(source, sourceWidth, sourceHeight, x, y, 0xFFFF00); // Health HUD marker.
        rgb(source, sourceWidth, sourceHeight, 0, 0, 0xFF0000); // Four REC corner markers.
        rgb(source, sourceWidth, sourceHeight, sourceWidth - 1, 0, 0x00FF00);
        rgb(source, sourceWidth, sourceHeight, 0, sourceHeight - 1, 0x0000FF);
        rgb(source, sourceWidth, sourceHeight, sourceWidth - 1, sourceHeight - 1, 0xFFFFFF);

        ByteBuffer luma = ByteBuffer.allocate(WIDTH * HEIGHT);
        ByteBuffer u = ByteBuffer.allocate(1 + CHROMA_ROW * HEIGHT / 2).position(1);
        ByteBuffer v = ByteBuffer.allocate(1 + CHROMA_ROW * HEIGHT / 2).position(1);
        DemoFramePixels.requireExactSize(sourceWidth, sourceHeight, WIDTH, HEIGHT);
        DemoFramePixels.pack(source, WIDTH, HEIGHT,
                new DemoFramePixels.Plane(luma, WIDTH, 1),
                new DemoFramePixels.Plane(u, CHROMA_ROW, 2),
                new DemoFramePixels.Plane(v, CHROMA_ROW, 2));

        expect(luma, 0, 82, "top left REC");
        expect(luma, WIDTH - 1, 144, "top right REC");
        expect(luma, (HEIGHT - 1) * WIDTH, 41, "bottom left REC");
        expect(luma, HEIGHT * WIDTH - 1, 235, "bottom right REC");
        expect(luma, (HEIGHT - 2) * WIDTH, 210, "life marker at left edge");
        int firstChroma = 1;
        expect(u, firstChroma, 90, "top left chroma U");
        expect(v, firstChroma, 240, "top left chroma V");
        expect(u, firstChroma + 1, 0, "codec pixel stride gap");
    }

    public static void main(String[] args) {
        packExact();
        for (int[] phone : new int[][] {{2408, 1080}, {1920, 1080}, {1280, 719}}) {
            try {
                DemoFramePixels.requireExactSize(phone[0], phone[1], 1280, 720);
                throw new AssertionError("Accepted a drawable that differs from the encoder dimensions");
            } catch (IllegalArgumentException expected) {
                if (!expected.getMessage().contains("1280x720")) throw expected;
            }
        }
        DemoFramePixels.requireExactSize(1280, 720, 1280, 720);
        System.out.println("Exact-size YUV preserved native HUD/REC edge tags and rejected mismatched drawable sizes.");
    }
}
