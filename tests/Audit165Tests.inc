// Round 165q (audit165): independent check of the #4 / #9 / #11 / #8 fixes (docs/analise/REA_rodada165q.md)

TEST (audit165_drop_targets_take_every_sample_the_browser_lists)
{
    // FL's own pack samples are WavPack (.wv): the Browser listed and previewed them, but the Channel Rack ignored
    // them when dropped (it only knew wav/aif/flac/ogg/mp3). Every drop target now asks one list (core/SampleFiles.h).
    using lynx::isSampleExtension;
    for (const auto* ext : { "wv", ".wv", "WV", "wav", ".WAV", "aif", "aiff", "flac", "ogg", "mp3", "m4a", ".M4A", "aac" })
        CHECK (isSampleExtension (ext));
    for (const auto* ext : { "", ".", "mid", ".sf2", "flp", "wave", "w", "txt", "mp", "m4", "mp4", "m4v" })
        CHECK (! isSampleExtension (ext));
    // + FL's .speech (round 168b), Kontakt's .ncw (round 190ii), M4A / AAC through the system's decoder (round 190ud, #375),
    // Opus and WebM / Matroska audio (round 190xc)
    CHECK (lynx::sampleFileExtensions.size() == 14);
    for (const auto* ext : { "m4a", ".m4a", "M4A", "aac", ".AAC" })
        CHECK (lynx::isSystemDecodedExtension (ext));
    for (const auto* ext : { "wav", "mp3", "ogg", "flac", "mp4", "", "m4" })
        CHECK (! lynx::isSystemDecodedExtension (ext));
}
