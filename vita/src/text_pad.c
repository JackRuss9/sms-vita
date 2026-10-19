/* vita-elf-create appends the Vita's module information (a few KiB) to the
 * end of the program's first segment (code and read-only data), and fails if
 * the data segment, which starts at the next 64 KiB boundary, leaves too
 * little room ("Cannot allocate N bytes for SCE data at end of segment 0;
 * segment 1 overlaps"). build.sh then sets SMS_VITA_TEXT_PAD: this many bytes
 * of read-only data push the first segment's end past that boundary, so the
 * data segment moves to the next one and the room is there. */
#ifndef SMS_VITA_TEXT_PAD
#define SMS_VITA_TEXT_PAD 0
#endif
#if SMS_VITA_TEXT_PAD > 0
__attribute__((used, aligned(4))) const unsigned char sms_vita_text_pad[SMS_VITA_TEXT_PAD] = {1};
#endif
