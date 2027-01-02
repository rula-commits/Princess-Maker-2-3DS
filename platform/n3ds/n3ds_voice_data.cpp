// The small voice, part of the program. Sources: see THIRD_PARTY_NOTICES.md.
#ifdef __3DS__
__asm__(".section .rodata\n.balign 4\n"
        ".global gVoiceWordData\ngVoiceWordData:\n.incbin \"platform/n3ds/voice_words.dic\"\n"
        ".global gVoiceWordDataEnd\ngVoiceWordDataEnd:\n.balign 4\n"
        ".global gVoiceSoundData\ngVoiceSoundData:\n.incbin \"platform/n3ds/voice_mei.htsvoice\"\n"
        ".global gVoiceSoundDataEnd\ngVoiceSoundDataEnd:\n.balign 4\n.text\n");
#endif
