    // Round 190xc (0.1.35 "Get from a link", follow-up of 190xa): LYNX's own Opus / WebM audio reader, and in builds with the
    // downloader its JavaScript runtime.
    //  1. a small Ogg Opus file (made by tests/Opus190xcTests.inc's writer, kept here as bytes) and a WebM with Vorbis (JUCE's
    //     encoder, put in WebM by core/OpusDecode's writer) open through LYNX's formats and the sample library, at their
    //     length; an audio-only .webm is a sample (Browser, drops, Analyse sample), a .webm with a video track stays a video;
    //  2. (builds with the downloader) a page that brings WebM audio is kept as it is, with no ffmpeg, and analysed (120 BPM,
    //     A minor); against a local HTTP server (no network) the JavaScript runtime installs from a zip checked against the
    //     release's checksum file and GitHub's digest, a checksum that doesn't match (or two that disagree) installs
    //     nothing, the update keeps a current copy, Remove deletes it; LYNX standing in for the downloader: a site that needs
    //     a runtime gives the "JavaScript runtime" error, the panel offers it ("Install a JavaScript runtime?"), installs it
    //     and gets the link again with --js-runtimes deno:<path>; an old downloader that refuses the option runs again
    //     without it;
    //  3. no modal window, no process, no file left (the check's own folders).
    // Included in the app class of Main.cpp; --round190xctest <report> and --selftest "round190xc"; --round190xcshot <prefix>.
    static const std::vector<std::uint8_t>& round190xcOpusFixture()
    {
        // 0.5 s of 440 Hz, mono, 20 kb/s Ogg Opus (opus190xc::tone / encode / testfiles::oggOpus)
        static const std::vector<std::uint8_t> bytes {
0x4F,0x67,0x67,0x53,0x00,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x0C,0x19,0x00,0x00,0x00,0x00,0x00,0x00,0xA7,0x7D,
0x41,0x34,0x01,0x13,0x4F,0x70,0x75,0x73,0x48,0x65,0x61,0x64,0x01,0x01,0x38,0x01,0x80,0xBB,0x00,0x00,0x00,0x00,0x00,0x4F,
0x67,0x67,0x53,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x0C,0x19,0x00,0x00,0x01,0x00,0x00,0x00,0xEA,0xFB,0x4D,
0xCE,0x01,0x14,0x4F,0x70,0x75,0x73,0x54,0x61,0x67,0x73,0x04,0x00,0x00,0x00,0x4C,0x59,0x4E,0x58,0x00,0x00,0x00,0x00,0x4F,
0x67,0x67,0x53,0x00,0x00,0xF8,0x5E,0x00,0x00,0x00,0x00,0x00,0x00,0x0C,0x19,0x00,0x00,0x02,0x00,0x00,0x00,0xD5,0xEC,0x81,
0xED,0x19,0x4F,0x3D,0x38,0x40,0x3C,0x3A,0x40,0x36,0x37,0x3D,0x37,0x3C,0x37,0x3C,0x41,0x3A,0x38,0x59,0x44,0x3F,0x40,0x3B,
0x33,0x33,0x33,0x78,0x82,0x88,0xB7,0x6C,0x9E,0x99,0xAC,0x00,0x00,0x04,0x23,0xC3,0xB2,0x1A,0xF7,0x4F,0xF7,0xD8,0x2A,0x86,
0x58,0xDF,0x20,0xB8,0x1C,0xCF,0x3F,0xDC,0xA6,0xF6,0x57,0x6C,0x53,0x2B,0xD8,0xD9,0x2A,0xEB,0x89,0xEA,0xDE,0x23,0x5F,0x47,
0x00,0x0D,0xF6,0x87,0x74,0x92,0x45,0x67,0xCE,0x0C,0x90,0x70,0xA4,0xFB,0x2C,0xF3,0x23,0x30,0x5B,0x8F,0x68,0x01,0x82,0x45,
0x01,0xF1,0x25,0x1A,0xAC,0xA0,0x0F,0x39,0xDB,0x43,0x78,0xA7,0x19,0x1F,0x57,0xDE,0x82,0x12,0x2A,0xA5,0xA1,0x98,0x18,0x5D,
0xE2,0xEC,0x61,0x18,0xDD,0xEC,0x90,0x06,0x7A,0xB3,0x5E,0xB0,0x86,0x93,0x3D,0x7C,0xA1,0xF0,0x29,0x78,0x74,0xCA,0xB5,0xE0,
0x2B,0xC7,0xFE,0x27,0x1E,0xCE,0x3D,0x94,0x54,0x4B,0xA5,0xDB,0x21,0xEE,0x14,0x8F,0x3F,0x2E,0xD9,0x21,0x85,0x65,0x07,0x78,
0x9D,0x69,0xCC,0x10,0x59,0xD2,0x66,0xD3,0x2E,0xC0,0xED,0x0B,0xF0,0xBB,0xF4,0x77,0x97,0x6F,0x2A,0x59,0xE8,0x57,0x1E,0xC8,
0x4D,0x17,0x2D,0xF7,0x06,0xB6,0x3C,0x4C,0xD0,0xF9,0x73,0xCA,0x01,0x1F,0xA4,0xFE,0xA1,0x88,0x25,0x08,0x33,0x07,0xB6,0x6E,
0xD9,0xBA,0xBE,0x9A,0x5D,0x19,0x05,0x78,0x9D,0x69,0xCC,0x10,0x59,0xD2,0x61,0x40,0x0D,0xA7,0x2B,0x99,0x13,0x98,0x45,0x16,
0xC8,0xAA,0x06,0xCB,0x81,0xD7,0x37,0x38,0x62,0x1D,0xB0,0xAE,0x14,0xB9,0x82,0x76,0x36,0x37,0x12,0x45,0x38,0x25,0xCC,0x82,
0x56,0x9E,0xFA,0x64,0x0C,0x86,0x9A,0x04,0x9E,0xB7,0xB8,0x41,0x4A,0xCD,0x91,0x57,0x36,0xE5,0x31,0xC6,0x98,0x98,0x9E,0x78,
0x9D,0x69,0xCC,0x10,0x59,0xD2,0x60,0x9D,0xD3,0x18,0x05,0xB9,0xA7,0x2B,0xB9,0xD9,0x75,0x34,0xB9,0xAB,0xAF,0x44,0xB7,0x04,
0x69,0x45,0x43,0x35,0x27,0x7F,0x2E,0xF3,0xFF,0xF6,0x14,0x29,0xB5,0xA4,0x0E,0xAD,0xA5,0x4F,0xF3,0x71,0x30,0x78,0x18,0x61,
0xB3,0x82,0x7E,0x84,0x55,0x14,0x9C,0x34,0x19,0x28,0x84,0x78,0x9D,0x68,0xF9,0x69,0x3E,0xB4,0xF1,0xCE,0x1F,0x68,0xB7,0x3C,
0x22,0xA3,0xBB,0x13,0x40,0xE4,0x1F,0x42,0xA3,0x2E,0xAE,0x82,0xAA,0x3E,0x12,0x39,0x08,0x01,0x82,0xBB,0xCF,0x38,0xB1,0xAA,
0x3C,0x46,0x54,0x88,0xF9,0xA5,0x58,0xC9,0x8C,0x61,0xB9,0x3A,0xEA,0xC8,0x65,0xA2,0x93,0x86,0xEB,0x6B,0x06,0x78,0x9E,0xB2,
0x2C,0x10,0x59,0xD2,0x61,0x3F,0xF7,0xF1,0x91,0x64,0x0D,0xF4,0x39,0x7E,0xE4,0x04,0x6A,0x16,0x67,0x82,0x01,0x69,0x9B,0x2D,
0xA9,0x8B,0x9E,0x7D,0xD7,0xDB,0xD8,0x1B,0x16,0x4F,0x83,0x44,0x91,0xEF,0x39,0x8A,0x97,0xFF,0x56,0x5D,0xA4,0xA8,0x1B,0x06,
0xD8,0x0B,0xE8,0x52,0xDD,0x9D,0xDE,0xAE,0xD9,0x21,0x85,0x65,0x06,0x78,0x9E,0xB1,0x59,0x6F,0xC9,0x6C,0x1A,0x39,0xF9,0x98,
0x99,0x1C,0xE3,0x2F,0x7D,0x97,0x2A,0xB0,0x1D,0xFB,0xE7,0x52,0x73,0xC1,0xAA,0x81,0xCB,0x6F,0x20,0x27,0x32,0x46,0xCF,0x39,
0x6D,0x93,0x7B,0x20,0xC1,0xE7,0x2D,0xF7,0x1E,0xF6,0xDE,0x04,0x6C,0xC1,0x81,0xE2,0x5D,0x19,0x2E,0x78,0x9E,0xB2,0x2C,0x10,
0x59,0xD2,0x61,0x40,0x0C,0xF2,0x00,0x37,0x6C,0x39,0x71,0x1E,0x52,0xA3,0xD9,0x66,0x5A,0xA6,0x49,0xCA,0x79,0xCA,0x33,0x16,
0xEA,0x25,0x37,0xB4,0xBA,0x40,0x45,0xA4,0x18,0x7F,0x79,0x66,0xA4,0xF7,0x2A,0xF0,0x4D,0x15,0x04,0x69,0x65,0x31,0xC6,0x98,
0x98,0x87,0x78,0x9E,0xB2,0x2C,0x10,0x59,0xD2,0x61,0x02,0xBA,0x96,0x66,0x28,0xC6,0xD4,0x9B,0x55,0xCD,0xEE,0x92,0xD6,0x35,
0xAA,0xA6,0x5B,0x39,0xAC,0x18,0xA6,0x0F,0x4A,0x08,0x99,0xCA,0xC6,0x66,0xAB,0xED,0x75,0x91,0xE9,0x27,0xDA,0x86,0xBC,0xC1,
0xA5,0xC7,0x18,0x4D,0x7F,0xAC,0x67,0xC5,0x30,0xDF,0xE9,0x30,0x19,0x28,0xA9,0x78,0x9E,0xB1,0x59,0x69,0x3E,0xB4,0xED,0x97,
0xCF,0xD9,0x1C,0xC8,0x87,0x31,0xAC,0xFA,0x33,0x44,0xDA,0xBC,0x45,0xA1,0x8C,0xF3,0xF6,0x34,0xCE,0x12,0x6B,0x14,0x6A,0xF5,
0x6D,0x4E,0xBE,0x7A,0x8E,0x8D,0xBF,0x49,0x6D,0xE6,0x22,0x2D,0xA2,0x4E,0xB4,0x44,0xAF,0xE9,0x33,0x3B,0x49,0x05,0x78,0x9F,
0xFA,0x8C,0x10,0x59,0xD2,0x61,0x3F,0xD3,0x21,0xDC,0xA5,0x8B,0xBF,0xB6,0x5C,0xC9,0x5E,0x83,0x62,0xDE,0xDA,0xC7,0xCF,0x0C,
0xA9,0x5B,0x74,0x52,0xD9,0xAC,0x35,0x2F,0xC3,0x2D,0x9C,0x0D,0xAB,0xA4,0x36,0xC6,0xA7,0x15,0x0C,0x64,0xFC,0x37,0xC4,0x9B,
0x23,0x76,0xFC,0x41,0x5B,0xFE,0xC9,0x85,0x65,0x2E,0x78,0x9F,0xF9,0xB9,0x6F,0xC9,0x6B,0x99,0x18,0x31,0x93,0x6D,0x14,0x77,
0xF1,0x87,0xB0,0xE9,0xF8,0x6E,0xB9,0xA2,0xE4,0x9D,0xAD,0x50,0xF1,0x5E,0x8E,0x9B,0xFE,0x4B,0xD5,0x0E,0x5A,0xE0,0x99,0x38,
0xB0,0x9D,0x6E,0xE6,0x21,0xCB,0x1D,0x52,0x29,0x1E,0x8D,0xBA,0xBE,0x9A,0x5D,0x19,0x76,0x78,0x9F,0xFA,0x8C,0x10,0x59,0xD2,
0x61,0x3C,0xE6,0xEA,0xCA,0xC8,0x51,0x03,0xBB,0xD4,0x15,0xA1,0x2B,0x2A,0x8A,0x1C,0xBE,0x16,0x4A,0x06,0x45,0x06,0x73,0x10,
0xA7,0x76,0x99,0xF2,0xDD,0xA9,0x1E,0xA9,0xBB,0xB3,0x56,0x5E,0xBB,0x5C,0x62,0x01,0x3E,0x9B,0x21,0x55,0xED,0x33,0xD2,0x30,
0x2E,0x25,0x3D,0xED,0x05,0x78,0x9F,0xFA,0x8C,0x10,0x59,0xD2,0x60,0x9D,0xD3,0x16,0x5C,0xB4,0x01,0x35,0xFB,0x44,0x52,0xC5,
0xD8,0x39,0x45,0xFF,0xDB,0xB5,0x85,0xCB,0x58,0x1F,0xCE,0x4D,0x8C,0x72,0x10,0xE5,0x7A,0x18,0x1C,0xC3,0x94,0x3D,0xFE,0x71,
0x53,0xE4,0x70,0x39,0x8B,0x13,0x8B,0x3F,0xC0,0x1E,0x9B,0x55,0xB3,0xA7,0xF7,0x89,0x14,0x9C,0x34,0x19,0x28,0xAE,0x78,0x9F,
0xF9,0xB9,0x69,0x3E,0xB4,0xED,0x98,0x60,0x65,0xF8,0xAE,0x76,0x5C,0x1A,0x32,0x94,0xA3,0x08,0xC4,0xB1,0x06,0x4E,0x35,0xA0,
0x72,0x28,0x24,0x69,0xA0,0x15,0x61,0x5A,0xBB,0x83,0xF7,0x65,0x91,0x77,0x02,0x16,0xC3,0x28,0x48,0x1C,0x07,0x1E,0xBF,0xC9,
0xA6,0xA6,0x31,0x4E,0x7F,0x3B,0x49,0x29,0x78,0xA0,0x11,0x1F,0xE8,0x95,0xBB,0xBC,0x4D,0xCF,0xF4,0xFF,0x43,0x7C,0x7C,0x79,
0xB4,0xAB,0x84,0x9E,0x6F,0x69,0x2D,0x8F,0x78,0x86,0xAF,0xE1,0x43,0x97,0xC7,0x24,0x6E,0x63,0x5D,0x17,0xED,0x47,0x5C,0x5A,
0x36,0x79,0x5A,0x3E,0xCC,0x79,0x07,0x4B,0xC2,0x79,0xD0,0x8E,0xF9,0x85,0x65,0x33,0x78,0xA1,0x42,0x19,0x6F,0xC9,0x6B,0x99,
0x15,0xD7,0x98,0x74,0xEF,0xB9,0x4D,0x57,0x39,0x97,0x24,0x65,0x10,0x92,0x84,0x41,0x3D,0x08,0xCA,0xBD,0x99,0x5D,0x44,0xF7,
0xE1,0xCE,0xB7,0x7F,0x7B,0x3F,0xA6,0x89,0x74,0xDF,0x9F,0xD8,0xB1,0xC9,0x5E,0xE3,0x13,0x21,0x9A,0xE4,0xBF,0xA6,0xCC,0x0B,
0x21,0x81,0xE2,0x5D,0x19,0x7B,0x63,0x29,0xFE,0x5C,0x20,0xAE,0x71,0x01,0x4B,0x9B,0x47,0x30,0xDD,0xB5,0xDB,0x30,0x2C,0x6A,
0x20,0xB5,0x33,0x80,0x30,0x01,0x0C,0x7A,0xCB,0xF8,0xAD,0x65,0x3B,0x77,0xF7,0x05,0xB9,0xB1,0x78,0x9B,0xF7,0xBE,0xA7,0x9F,
0x0B,0xE1,0x80,0x24,0xE9,0xBC,0xBB,0xC0,0x05,0x56,0xEF,0x60,0xAE,0xDF,0xFC,0x19,0x98,0xFB,0xB9,0x3E,0xC0,0xAC,0x62,0xC0,
0xA3,0x9D,0x30,0xB1,0x76,0x3A,0x1F,0x8C,0x7D,0x1D,0x54,0x85,0x03,0xC5,0xC8,0x39,0x9B,0xA8,0xBD,0x41,0x0C,0x20,0xEC,0xEC,
0xA9,0x87,0x7C,0x79,0xAE,0xF8,0xAC,0xAC,0xDD,0xDD,0x1E,0x73,0x77,0xB1,0xEA,0x1C,0x4E,0x2F,0x45,0x08,0xD4,0x75,0xE3,0xB6,
0x7A,0xEB,0x21,0x7C,0xE1,0x37,0xDE,0x53,0x54,0x45,0x28,0x9F,0xEB,0x5A,0xD4,0x54,0x13,0x94,0x37,0xDD,0x3B,0xA3,0x6A,0x27,
0xC6,0x1B,0x2F,0xE3,0x89,0xAF,0x23,0x91,0xB7,0x5C,0xD1,0x72,0xB9,0x9A,0x0B,0x4A,0xDD,0x20,0xA3,0xAE,0xF8,0xAD,0xB2,0xF0,
0x6A,0x37,0x00,0x3E,0xE3,0xE6,0xB5,0xF6,0x4C,0x27,0xDF,0x55,0x30,0x87,0x69,0x46,0xDA,0xA1,0x67,0xAA,0x70,0xC9,0xDD,0x1F,
0x74,0x84,0x05,0x3D,0xE0,0xB5,0xF6,0x18,0x38,0x88,0xBA,0xCF,0x6F,0xDA,0x89,0x3F,0x34,0x64,0x63,0xDA,0x86,0x91,0xF8,0x9C,
0xCF,0xE5,0x1F,0xA9,0xFF,0x5F,0xF8,0xCD,0x3A,0x5C,0xF7,0xAE,0xF8,0xAC,0xAC,0xCC,0xBD,0x8F,0x6B,0x01,0x2C,0x8F,0x79,0xCF,
0xF3,0x92,0xD4,0x83,0x55,0x4E,0xA0,0x74,0x3C,0xAD,0xB7,0xBA,0x5E,0xA3,0x5E,0x58,0x76,0x81,0x8C,0xA3,0x67,0x84,0x4D,0x26,
0xA8,0xB7,0x9C,0x72,0xBC,0x1A,0x3F,0x4D,0xB8,0x4D,0x5D,0xE1,0x7B,0x41,0x76,0x2A,0xAA,0x7B,0x69,0x0C,0x13,0xFF,0xAE,0xF8,
0xAD,0xB4,0x28,0x80,0x2A,0x8D,0xBB,0x20,0xF9,0xC0,0xF1,0xDC,0xE5,0x3F,0xA7,0x54,0xD4,0x55,0x91,0xA3,0xD1,0xCF,0xAB,0xC4,
0xDF,0xAF,0xFD,0x37,0xD4,0x8A,0x7C,0x06,0x12,0x27,0x74,0x39,0x86,0x95,0x79,0x6E,0xFA,0xEF,0x39,0x77,0xD5,0xC9,0xFB,0xD8,
0x0D,0xAE,0xF8,0xAB,0xB9,0xCC,0xF6,0x18,0x86,0x52,0x15,0x97,0x6F,0x50,0xA0,0x5F,0xBA,0x36,0x43,0x64,0x33,0x4B,0x2B,0xF3,
0xB6,0x03,0x93,0xEC,0xEA,0xC7,0xC8,0x27,0xB1,0x76,0x49,0xFC,0x28,0x30,0xB0,0x4C,0x92,0x36,0x69,0x21,0xC4,0x75,0x52,0xF6,
0x36,0x9E,0x4A,0x03,0xAE,0xF8,0xAC,0xAC,0xDD,0x2D,0x76,0x56,0xD8,0xC5,0x12,0x52,0x70,0x4A,0x73,0x71,0x3E,0xEA,0xDA,0xB5,
0x51,0xDC,0xD3,0xBF,0x8E,0xB8,0x44,0xE9,0xC4,0xB4,0x23,0x5B,0x75,0x34,0x65,0x7E,0xF3,0x4B,0x19,0x1A,0x7A,0x90,0x1D,0xC7,
0x97,0xBE,0x77,0x55,0xE8,0x5C,0xF9,0xAE,0x4F,0x67,0x67,0x53,0x00,0x04,0xF8,0x5E,0x00,0x00,0x00,0x00,0x00,0x00,0x0C,0x19,
0x00,0x00,0x03,0x00,0x00,0x00,0x0D,0xD5,0x36,0xDE,0x01,0x33,0xF8,0xB5,0x40,0xAD,0x1C,0xCB,0x86,0xB9,0x67,0x35,0x2F,0xC7,
0xA8,0xC2,0xEE,0x66,0x5E,0x92,0x97,0x3C,0x10,0xAF,0x47,0x4D,0xD5,0xE9,0x89,0xFA,0xBF,0x2B,0x27,0x63,0x23,0x1A,0xF7,0xDB,
0x17,0x61,0x6E,0xDC,0x82,0x5B,0x43,0xAC,0xDD,0x5A,0xC4,0x89,0xFE,0x44,0xAC,
        };
        return bytes;
    }

    juce::String round190xcCheck (juce::String& log)
    {
        using namespace lynx;
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
        auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx-check190xc", "", false);
        folder.createDirectory();

        const auto seconds = [] (const SampleData& s) { return s.sampleRate > 0 ? (double) s.left.size() / s.sampleRate : 0.0; };
        // 1. reading Opus and WebM
        const auto opusFile = folder.getChildFile ("tone.opus");
        opusFile.replaceWithData (round190xcOpusFixture().data(), round190xcOpusFixture().size());
        {
            juce::AudioFormatManager formats;
            registerAudioFormats (formats);
            std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (opusFile));
            check ("an Ogg Opus file opens (LYNX's reader)", r != nullptr && r->getFormatName() == OpusAudioFormat::formatName && r->sampleRate == 48000.0
                                                                   && r->numChannels == 1 && r->lengthInSamples == 24000,
                   r != nullptr ? r->getFormatName() + " " + juce::String (r->lengthInSamples) : juce::String ("no reader"));
            // the same bytes named .ogg: JUCE's Vorbis reader says no, LYNX's takes it
            const auto asOgg = folder.getChildFile ("tone in ogg.ogg");
            opusFile.copyFileTo (asOgg);
            SampleLibrary library;
            const auto viaLibrary = library.load (asOgg.getFullPathName());
            check ("Opus in a .ogg file loads through the sample library", viaLibrary != nullptr && seconds (*viaLibrary) > 0.49 && seconds (*viaLibrary) < 0.51,
                   viaLibrary != nullptr ? juce::String (seconds (*viaLibrary)) : juce::String ("not loaded"));
        }
        SampleData loop;
        sampleanalysis::makeTestLoop (loop, 120.0, 8, 44100.0);
        juce::MemoryBlock oggBytes;
        {
            juce::OggVorbisAudioFormat vorbis;
            auto* stream = new juce::MemoryOutputStream (oggBytes, false);
            std::unique_ptr<juce::AudioFormatWriter> w (vorbis.createWriterFor (stream, 44100.0, 2, 16, {}, 8));
            if (w != nullptr)
            {
                const float* chans[] = { loop.left.data(), loop.right.empty() ? loop.left.data() : loop.right.data() };
                w->writeFromFloatArrays (chans, 2, (int) loop.left.size());
            }
            else
                delete stream;
        }
        const auto packets = opusdecode::testfiles::oggPackets (static_cast<const std::uint8_t*> (oggBytes.getData()), oggBytes.getSize());
        check ("JUCE's Vorbis encoder gave packets", packets.size() > 10, juce::String ((int) packets.size()));
        opusdecode::testfiles::Track vorbisTrack;
        vorbisTrack.codecId = "A_VORBIS";
        vorbisTrack.sampleRate = 44100.0;
        if (packets.size() > 3)
        {
            vorbisTrack.codecPrivate = opusdecode::testfiles::xiphLaced (std::vector<std::vector<std::uint8_t>> { packets[0], packets[1], packets[2] });
            vorbisTrack.packets.assign (packets.begin() + 3, packets.end());
        }
        const auto writeFile = [] (const juce::File& f, const std::vector<std::uint8_t>& b) { return f.replaceWithData (b.data(), b.size()); };
        const auto webm = folder.getChildFile ("check loop.webm");
        writeFile (webm, opusdecode::testfiles::matroska (vorbisTrack));
        opusdecode::testfiles::Layout withVideo;
        withVideo.videoTrackFirst = true;
        const auto video = folder.getChildFile ("check video.webm");
        writeFile (video, opusdecode::testfiles::matroska (vorbisTrack, withVideo));
        {
            check ("an audio-only .webm is audio only", isAudioOnlyMatroska (webm) && ! isAudioOnlyMatroska (video));
            check ("an audio-only .webm is a sample (Browser, drops, Analyse sample), not a video",
                   SampleLibrary::isSampleFile (webm) && ! videotracks::isVideoFile (webm));
            check ("a .webm with a video track is a video", ! SampleLibrary::isSampleFile (video) && videotracks::isVideoFile (video));
            check (".opus, .weba and .mka are sample files", SampleLibrary::isSampleFile (opusFile) && SampleLibrary::isSampleFile (juce::File ("/x/a.weba"))
                                                                && SampleLibrary::isSampleFile (juce::File ("/x/a.MKA")));
            SampleLibrary library;
            const auto r = library.load (webm.getFullPathName());
            const auto expected = seconds (loop);
            check ("the WebM Vorbis loop loads at its length", r != nullptr && ! r->right.empty() && std::abs (seconds (*r) - expected) < 0.05,
                   r != nullptr ? juce::String (seconds (*r)) + " s of " + juce::String (expected) : juce::String ("not loaded"));
            check ("a damaged .webm does not open", [&] {
                const auto bad = folder.getChildFile ("bad.webm");
                juce::MemoryBlock b;
                webm.loadFileAsData (b);
                b.setSize (200);
                bad.replaceWithData (b.getData(), b.getSize());
                const auto s = library.load (bad.getFullPathName());
                return s == nullptr || s->left.empty();
            }());
        }

#if ! LYNX_DOWNLOADER
        log << "     (no more items in this build)\n";
#elif ! (JUCE_LINUX || JUCE_WINDOWS)
        log << "     downloader items: skipped on this platform (the check pumps the message queue)\n";
#else
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            do
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            } while (juce::Time::getMillisecondCounter() < end);
        };
        const auto waitFor = [&settle] (const std::function<bool()>& done, int ms) {
            for (int t = 0; t < ms; t += 20)
            {
                if (done())
                    return true;
                settle (20);
            }
            return done();
        };
        const auto field = [] (const juce::String& state, const juce::String& name) {
            return state.fromFirstOccurrenceOf (";" + name + "=", false, false).upToFirstOccurrenceOf (";", false, false);
        };
        const auto base = folder.getChildFile ("profile");
        base.createDirectory();
        downloader::setFoldersForCheck (base);
        const auto linkFolder = folder.getChildFile ("Downloaded");
        analysesample::setLinkFolderForCheck (linkFolder);
        const auto setEnv = [] (const char* name, const juce::String& value) { downloader::setEnvForCheck (name, value); };
        const auto self = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
        const auto record = folder.getChildFile ("fake-args.txt");
        setEnv ("LYNX_FAKE_DOWNLOADER_ARGS", record.getFullPathName());
        {
            auto s = downloader::loadSettings();
            s.customPath = self.getFullPathName().toStdString();
            s.consent = true;
            downloader::saveSettings (s);
        }
        const auto tool = downloader::currentTool();
        const auto argsGiven = [&record] {
            juce::StringArray a;
            a.addLines (record.loadFileAsString());
            a.removeEmptyStrings();
            return a;
        };

        // 2a. a page that brings WebM audio: kept as it is (no ffmpeg), analysed
        {
            setEnv ("LYNX_FAKE_DOWNLOADER", "ok");
            setEnv ("LYNX_FAKE_DOWNLOADER_SOURCE", webm.getFullPathName());
            hideFfmpegForTests (true);
            const auto r = downloader::download (tool, "https://example.org/beats/webm", linkFolder, {}, {});
            hideFfmpegForTests (false);
            check ("WebM audio is saved as it is, with no ffmpeg", r.error.isEmpty() && r.saved.getFileName() == "Fake title.webm" && r.saved.isAChildOf (linkFolder),
                   r.error + " " + r.saved.getFullPathName());
            const auto f = argsGiven();
            check ("the format order asks for Opus and Vorbis first", f[f.indexOf ("-f") + 1].unquoted() == juce::String (downloader::formatSelector (true))
                                                                        || f[f.indexOf ("-f") + 1].unquoted() == juce::String (downloader::formatSelector (false)),
                   f[f.indexOf ("-f") + 1]);
            check ("no JavaScript runtime is handed over while LYNX has none", ! f.contains ("--js-runtimes"));
            AudioEngine offline (false);
            offline.setSong (makeNewProject());
            auto panel = analysesample::makePanel (offline, { r.saved, -1, {} });
            const auto ready = waitFor ([&] { return analysesample::panelReady (*panel); }, 30000);
            const auto state = analysesample::panelState (*panel);
            check ("the panel analyses the WebM (120 BPM, A minor)", ready && std::abs (field (state, "bpm").getDoubleValue() - 120.0) <= 0.5 && field (state, "key") == "A minor",
                   state.substring (0, 160));
            panel.reset();
            settle (50);
        }

        // 2b. the JavaScript runtime from a local server
        if (offline::enabled())
            log << "     server items: skipped (offline mode)\n";
        else
        {
            struct Server final : public juce::Thread
            {
                juce::StreamingSocket socket;
                std::map<juce::String, juce::MemoryBlock> files;
                std::atomic<int> zipHits { 0 };
                juce::String zipName;
                std::mutex lock;
                Server() : juce::Thread ("check190xc http") {}
                void run() override
                {
                    while (! threadShouldExit())
                    {
                        if (socket.waitUntilReady (true, 100) <= 0)
                            continue;
                        std::unique_ptr<juce::StreamingSocket> c (socket.waitForNextConnection());
                        if (c == nullptr)
                            continue;
                        juce::String request;
                        char buf[2048];
                        while (! request.contains ("\r\n\r\n") && c->waitUntilReady (true, 2000) > 0)
                        {
                            const auto n = c->read (buf, (int) sizeof (buf), false);
                            if (n <= 0)
                                break;
                            request += juce::String::fromUTF8 (buf, n);
                        }
                        const auto path = request.fromFirstOccurrenceOf (" ", false, false).upToFirstOccurrenceOf (" ", false, false);
                        juce::MemoryBlock body;
                        int status = 404;
                        {
                            const std::lock_guard<std::mutex> l (lock);
                            if (const auto it = files.find (path); it != files.end())
                            {
                                body = it->second;
                                status = 200;
                                if (path.endsWith (zipName))
                                    ++zipHits;
                            }
                        }
                        const auto head = "HTTP/1.1 " + juce::String (status) + (status == 200 ? " OK" : " Not Found")
                                          + "\r\nContent-Type: application/octet-stream\r\nContent-Length: " + juce::String ((int) body.getSize())
                                          + "\r\nConnection: close\r\n\r\n";
                        c->write (head.toRawUTF8(), (int) head.getNumBytesAsUTF8());
                        if (body.getSize() > 0)
                            c->write (body.getData(), (int) body.getSize());
                        c->close();
                    }
                }
            } server;
           #if JUCE_WINDOWS
            const char* os = "windows";
           #else
            const char* os = "linux";
           #endif
           #if defined(__aarch64__) || defined(_M_ARM64)
            const char* cpu = "arm64";
           #else
            const char* cpu = "x86_64";
           #endif
            const auto asset = juce::String (downloader::jsRuntimeAssetFor (os, cpu));
            server.zipName = asset;
            const auto programName = downloader::ownJsRuntime().getFileName();
            // the release's zip: the program (random bytes stand in for it) at its top level, and a stray file
            juce::MemoryBlock program;
            {
                juce::Random r (1900);
                program.setSize (200000);
                for (std::size_t i = 0; i < program.getSize(); ++i)
                    static_cast<unsigned char*> (program.getData())[i] = (unsigned char) r.nextInt (256);
            }
            const auto makeZip = [] (const juce::String& entry, const juce::MemoryBlock& data) {
                juce::ZipFile::Builder b;
                b.addEntry (new juce::MemoryInputStream (data, false), 6, entry, juce::Time::getCurrentTime());
                b.addEntry (new juce::MemoryInputStream ("readme", 6, false), 6, "README.txt", juce::Time::getCurrentTime());
                juce::MemoryOutputStream out;
                b.writeToStream (out, nullptr);
                return out.getMemoryBlock();
            };
            const auto zip = makeZip (programName, program);
            const auto zipHash = juce::String (sha256Hex ((const std::uint8_t*) zip.getData(), zip.getSize()));
            const auto listening = server.socket.createListener (0, "127.0.0.1");
            const auto port = server.socket.getBoundPort();
            check ("the local HTTP server listens", listening && port > 0);
            if (listening && port > 0)
            {
                server.startThread();
                const auto url = "http://127.0.0.1:" + juce::String (port);
                const auto publish = [&] (const juce::String& tag, const juce::MemoryBlock& zipBytes, const juce::String& sums, const juce::String& digest) {
                    const auto json = "{\"tag_name\":\"" + tag + "\",\"name\":\"" + tag + "\",\"html_url\":\"" + url + "/r\",\"draft\":false,\"prerelease\":false,"
                                      + "\"assets\":[" + (sums.isEmpty() ? juce::String() : "{\"name\":\"" + asset + ".sha256sum\",\"size\":100,\"digest\":null,\"browser_download_url\":\"" + url + "/dl/" + asset + ".sha256sum\"},")
                                      + "{\"name\":\"" + asset + "\",\"size\":" + juce::String ((int) zipBytes.getSize()) + ",\"digest\":" + (digest.isEmpty() ? juce::String ("null") : "\"" + digest + "\"")
                                      + ",\"browser_download_url\":\"" + url + "/dl/" + asset + "\"},"
                                      + "{\"name\":\"deno_src.tar.gz\",\"size\":1,\"browser_download_url\":\"" + url + "/dl/deno_src.tar.gz\"}]}";
                    const std::lock_guard<std::mutex> l (server.lock);
                    server.files.clear();
                    server.files["/releases/latest"] = juce::MemoryBlock (json.toRawUTF8(), json.getNumBytesAsUTF8());
                    server.files["/dl/" + asset] = zipBytes;
                    if (sums.isNotEmpty())
                        server.files["/dl/" + asset + ".sha256sum"] = juce::MemoryBlock (sums.toRawUTF8(), sums.getNumBytesAsUTF8());
                };
                downloader::setJsReleaseUrlForCheck (url + "/releases/latest");
                const auto own = downloader::ownJsRuntime();
                const auto zero = juce::String::repeatedString ("0", 64);
                // checksum file and digest disagree: nothing
                publish ("v2.9.8", zip, zipHash + "  " + asset + "\n", "sha256:" + zero);
                auto error = downloader::installJsRuntimeBlocking();
                check ("two checksums that disagree install nothing", error.contains ("two different") && ! own.exists(), error);
                // the checksum file's hash is wrong: nothing, no partial file
                publish ("v2.9.8", zip, zero + "  " + asset + "\n", {});
                error = downloader::installJsRuntimeBlocking();
                check ("a checksum that doesn't match installs nothing", error.contains ("SHA-256") && ! own.exists(), error);
                check ("no partial file is left", downloader::toolsFolder().findChildFiles (juce::File::findFiles, false, "*.part").isEmpty());
                // neither a checksum file nor a digest: nothing
                publish ("v2.9.8", zip, {}, {});
                error = downloader::installJsRuntimeBlocking();
                check ("a release without any checksum installs nothing", error.contains ("checksum") && ! own.exists(), error);
                // a zip without the program: nothing
                const auto wrong = makeZip ("other-program", program);
                publish ("v2.9.8", wrong, {}, "sha256:" + juce::String (sha256Hex ((const std::uint8_t*) wrong.getData(), wrong.getSize())));
                error = downloader::installJsRuntimeBlocking();
                check ("a zip without the program installs nothing", error.contains (programName) && ! own.exists(), error);
                // PowerShell's form of the checksum file (Windows) and GitHub's digest, both right: installed
                publish ("v2.9.8", zip, "\r\nAlgorithm : SHA256\r\nHash      : " + zipHash.toUpperCase() + "\r\nPath      : C:\\a\\" + asset + "\r\n", "sha256:" + zipHash);
                error = downloader::installJsRuntimeBlocking();
                juce::MemoryBlock got;
                own.loadFileAsData (got);
                check ("install: the program is taken out of the checked zip", error.isEmpty() && got == program, error);
                check ("install: the release is recorded", downloader::loadSettings().jsInstalledTag == "v2.9.8" && downloader::loadSettings().jsLastCheckMs > 0);
                check ("install: in the check's own tools folder, nothing else left there", own.isAChildOf (base)
                                                                                           && downloader::toolsFolder().findChildFiles (juce::File::findFiles, false, "*.zip*").isEmpty());
               #if ! JUCE_WINDOWS
                check ("install: it can run (mode 755)", ::access (own.getFullPathName().toRawUTF8(), X_OK) == 0);
               #endif
                check ("LYNX's copy is the runtime in use", downloader::currentJsRuntime().source == downloader::Source::own);
                const auto hits = server.zipHits.load();
                error = downloader::installJsRuntimeBlocking ({}, {}, true);
                check ("update: a current copy is kept (nothing downloaded)", error.isEmpty() && server.zipHits.load() == hits, error);
                check ("remove: LYNX's copy goes", downloader::removeOwnJsRuntime() && ! own.exists() && downloader::loadSettings().jsInstalledTag.empty());

                // 2c. a site that needs a runtime: the error, then the panel's offer, the install, the same link again
                setEnv ("LYNX_FAKE_DOWNLOADER", "jsruntime");
                {
                    const auto r = downloader::download (tool, "https://example.org/needs-js", linkFolder, {}, {});
                    check ("a site that needs a JavaScript runtime says so", r.kind == downloader::ErrorKind::jsRuntime && r.saved == juce::File(), r.error);
                }
                {
                    AudioEngine offline (false);
                    offline.setSong (makeNewProject());
                    auto panel = analysesample::makePanel (offline, {});
                    analysesample::setLinkForCheck (*panel, "https://example.org/beats/needs-js");
                    analysesample::pressForCheck (*panel, "get");
                    const auto offered = waitFor ([&] {
                        auto* m = juce::Component::getCurrentlyModalComponent();
                        return m != nullptr && m->getComponentID() == "downloader.jsConsent";
                    }, 30000);
                    check ("the panel offers the JavaScript runtime", offered, analysesample::panelState (*panel).fromFirstOccurrenceOf ("status=", false, false));
                    if (auto* m = juce::Component::getCurrentlyModalComponent(); m != nullptr && m->getComponentID() == "downloader.jsConsent")
                        m->exitModalState (1); // Install
                    const auto done = waitFor ([&] { return analysesample::panelReady (*panel) && field (analysesample::panelState (*panel), "fetching") == "0"; }, 60000);
                    const auto state = analysesample::panelState (*panel);
                    check ("Install, then the same link again: saved and analysed", done && own.existsAsFile() && state.contains ("file=Fake title"), state.substring (0, 160));
                    const auto f = argsGiven();
                    check ("the runtime is handed over (--js-runtimes deno:<LYNX's copy>)",
                           f.contains ("--js-runtimes") && f[f.indexOf ("--js-runtimes") + 1].unquoted() == "deno:" + own.getFullPathName(),
                           f.contains ("--js-runtimes") ? f[f.indexOf ("--js-runtimes") + 1] : juce::String ("not given"));
                    panel.reset();
                    settle (100);
                }
                // an old downloader that doesn't know the option: run again without it
                setEnv ("LYNX_FAKE_DOWNLOADER", "oldjs");
                {
                    const auto r = downloader::download (tool, "https://example.org/old", linkFolder, {}, {});
                    check ("an old downloader runs again without --js-runtimes", r.error.isEmpty() && r.saved.existsAsFile() && ! argsGiven().contains ("--js-runtimes"), r.error);
                }
                check ("the settings page opens with the JavaScript runtime", [] {
                    auto page = downloader::makeSettingsPage();
                    std::function<bool (juce::Component&)> find = [&find] (juce::Component& c) {
                        if (c.getComponentID() == "downloader.jsTitle")
                            return true;
                        for (auto* k : c.getChildren())
                            if (find (*k))
                                return true;
                        return false;
                    };
                    return find (*page);
                }());
                downloader::removeOwnJsRuntime();
                server.signalThreadShouldExit();
                server.socket.close();
                server.stopThread (3000);
            }
            downloader::setJsReleaseUrlForCheck ({});
        }
        setEnv ("LYNX_FAKE_DOWNLOADER", {});
        setEnv ("LYNX_FAKE_DOWNLOADER_SOURCE", {});
        setEnv ("LYNX_FAKE_DOWNLOADER_ARGS", {});
        downloader::answerConsentForCheck (-1);
        downloader::answerJsConsentForCheck (-1);
        downloader::setFoldersForCheck ({});
        analysesample::setLinkFolderForCheck ({});
        check ("no downloader process left", downloader::runningProcessesForCheck() == 0);
        check ("no partial download folder left", linkFolder.findChildFiles (juce::File::findDirectories, false, ".lynx-downloading-*").isEmpty());
        // 3. nothing left open
        juce::PopupMenu::dismissAllActiveMenus();
        settle (40);
        while (auto* m = juce::Component::getCurrentlyModalComponent())
        {
            check ("no modal window left", false, m->getComponentID() + " " + m->getName());
            m->exitModalState (0);
            settle (40);
        }
#endif
        folder.deleteRecursively();
        return result;
    }

#if LYNX_DOWNLOADER
    // LYNX --round190xcshot <prefix> (round 190xc): the JavaScript runtime's offer, and Settings › Downloader with its new
    // section (not installed; installed), at 100 % and 150 %
    bool runRound190xcShot (const juce::String& prefix)
    {
        using namespace lynx;
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
#if JUCE_LINUX || JUCE_WINDOWS
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            do
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            } while (juce::Time::getMillisecondCounter() < end);
        };
        const auto both = [&prefix] (juce::Component& c, const juce::String& name) {
            savePng (c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f), prefix + "-" + name + ".png");
            savePng (c.createComponentSnapshot (c.getLocalBounds(), true, 1.5f), prefix + "-" + name + "@150.png");
        };
        const auto show = [&settle] (juce::Component& c) {
            c.addToDesktop (0);
            c.setVisible (true);
            settle (150);
        };
        auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("lynx-shot190xc", "", false);
        folder.createDirectory();
        downloader::setFoldersForCheck (folder.getChildFile ("profile"));
        {
            auto c = downloader::makeJsConsentForShot();
            show (*c);
            both (*c, "js-consent");
        }
        struct Backed final : public juce::Component
        {
            std::unique_ptr<juce::Component> page;
            explicit Backed (std::unique_ptr<juce::Component> p) : page (std::move (p)) { addAndMakeVisible (*page); }
            void paint (juce::Graphics& g) override { g.fillAll (theme::colour::bg2); }
            void resized() override { page->setBounds (getLocalBounds()); }
        };
        // (a PATH without a runtime, so the page shows LYNX's own state)
        const auto oldPath = juce::SystemStats::getEnvironmentVariable ("PATH", {});
       #if JUCE_WINDOWS
        downloader::setEnvForCheck ("PATH", "C:\\nonexistent-190xc");
       #else
        downloader::setEnvForCheck ("PATH", "/nonexistent-190xc");
       #endif
        {
            Backed page (downloader::makeSettingsPage());
            page.setSize (760, 640);
            show (page);
            settle (300);
            both (page, "settings-js-not-installed");
        }
        {
            // both helpers installed (copies of LYNX answer --version as each of them)
            auto st = downloader::loadSettings();
            st.installedTag = "2026.12.06";
            st.jsInstalledTag = "v2.9.8";
            st.consent = true;
            downloader::saveSettings (st);
            downloader::toolsFolder().createDirectory();
            const auto self = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
            for (const auto& f : { downloader::ownProgram(), downloader::ownJsRuntime() })
                if (! self.createSymbolicLink (f, true))
                    self.copyFileTo (f);
            downloader::setEnvForCheck ("LYNX_FAKE_DOWNLOADER", "ok");
            Backed page (downloader::makeSettingsPage());
            page.setSize (760, 640);
            show (page);
            settle (3000); // (the version queries)
            both (page, "settings-js-installed");
            downloader::setEnvForCheck ("LYNX_FAKE_DOWNLOADER", {});
        }
        downloader::setEnvForCheck ("PATH", oldPath);
        downloader::setFoldersForCheck ({});
        folder.deleteRecursively();
#else
        juce::ignoreUnused (prefix);
#endif
        return true;
    }
#endif

#if LYNX_DOWNLOADER
    // LYNX --round190xclive <link> <report> (round 190xc, by hand): the real downloader and the real JavaScript runtime from
    // their GitHub releases (checksums checked), then a page with Opus / WebM audio, with ffmpeg hidden: kept as it is,
    // opened by LYNX's own reader and analysed
    bool runRound190xcLive (const juce::String& link, const juce::File& report)
    {
        using namespace lynx;
        juce::String log;
        bool ok = false;
#if JUCE_LINUX || JUCE_WINDOWS
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        const auto settle = [] (int ms) {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
            do
            {
                for (int i = 0; i < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
                juce::Thread::sleep (2);
            } while (juce::Time::getMillisecondCounter() < end);
        };
        const auto field = [] (const juce::String& state, const juce::String& name) {
            return state.fromFirstOccurrenceOf (";" + name + "=", false, false).upToFirstOccurrenceOf (";", false, false);
        };
        auto folder = report.getParentDirectory().getChildFile ("live190xc");
        folder.createDirectory();
        downloader::setFoldersForCheck (folder.getChildFile ("profile"));
        const auto downloaded = folder.getChildFile ("Downloaded");
        analysesample::setLinkFolderForCheck (downloaded);
        auto t0 = juce::Time::getMillisecondCounterHiRes();
        const auto error = downloader::installBlocking();
        log << "downloader: " << (error.isEmpty() ? juce::String ("OK") : error) << " " << juce::String (downloader::loadSettings().installedTag) << " in "
            << juce::String ((juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0, 1) << " s, version " << downloader::queryVersion (downloader::ownProgram()) << "\n";
        t0 = juce::Time::getMillisecondCounterHiRes();
        const auto jsError = downloader::installJsRuntimeBlocking();
        const auto js = downloader::ownJsRuntime();
        log << "JavaScript runtime: " << (jsError.isEmpty() ? juce::String ("OK") : jsError) << " " << juce::String (downloader::loadSettings().jsInstalledTag) << " in "
            << juce::String ((juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0, 1) << " s, " << js.getFullPathName() << " ("
            << juce::String (js.getSize() / 1048576.0, 1) << " MB), version " << downloader::queryJsRuntimeVersion (js) << "\n";
        if (error.isEmpty())
        {
            hideFfmpegForTests (true);
            AudioEngine offline (false);
            offline.setSong (makeNewProject());
            auto panel = analysesample::makePanel (offline, {});
            downloader::answerConsentForCheck (1);
            downloader::answerJsConsentForCheck (1);
            analysesample::setLinkForCheck (*panel, link);
            const auto t1 = juce::Time::getMillisecondCounterHiRes();
            analysesample::pressForCheck (*panel, "get");
            for (int t = 0; t < 600000; t += 50)
            {
                settle (50);
                const auto s = analysesample::panelState (*panel);
                if (analysesample::panelReady (*panel))
                    break;
                if (t > 3000 && field (s, "fetching") == "0" && ! s.contains ("file=") && ! juce::ModalComponentManager::getInstance()->getNumModalComponents())
                    break;
            }
            const auto state = analysesample::panelState (*panel);
            log << "get (ffmpeg hidden): " << juce::String ((juce::Time::getMillisecondCounterHiRes() - t1) / 1000.0, 1) << " s\n" << state << "\n";
            ok = analysesample::panelReady (*panel) && field (state, "bpm").getDoubleValue() > 0.0;
            for (const auto& f : downloaded.findChildFiles (juce::File::findFiles, false))
            {
                juce::AudioFormatManager formats;
                registerAudioFormats (formats);
                std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (f));
                log << "saved: " << f.getFileName() << " (" << f.getSize() << " bytes), read by " << (r != nullptr ? r->getFormatName() : juce::String ("nothing"))
                    << (r != nullptr ? ", " + r->metadataValues.getValue ("Codec", "?") + " in " + r->metadataValues.getValue ("Container", "?") : juce::String()) << "\n";
            }
            downloader::answerConsentForCheck (-1);
            downloader::answerJsConsentForCheck (-1);
            panel.reset();
            hideFfmpegForTests (false);
        }
        downloader::setFoldersForCheck ({});
        analysesample::setLinkFolderForCheck ({});
#else
        juce::ignoreUnused (link);
        log << "not on this platform\n";
#endif
        report.replaceWithText (log + "round190xclive=" + (ok ? "OK" : "FAILED") + "\n");
        return ok;
    }
#endif
