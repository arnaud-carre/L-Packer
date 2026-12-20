//--------------------------------------------------------------------
//		L-Packer
//		Amiga & Atari executable packer
//		Written by Arnaud Carré aka Leonard/Oxygene (@leonard_coder)
//		https://github.com/arnaud-carre/L-Packer
//--------------------------------------------------------------------
				
#include <stdio.h>
#include <string.h>		// memcmp
#include <vector>
#include "bootstrap.h"
#include "bootstrap_data_gen.h"

static const Bootstrap sDataBootstrap =
{
	eAtari, kLz4, true, false, nullptr, 3 * 4		// dummy kLz4 and 12 bytes header for data mode
};


// Library mode (-library). Assembled from amiga_library.asm. RAMLIB calls the
// first segment with the segment list BPTR in A0 when the loaded file shows
// no Resident tag. The prefix rejects ordinary CLI starts, saves Exec's
// callee-saved registers and falls into the unchanged depacker, whose own
// "movem.l d0/a0,-(sp)" then keeps the segment list on the stack. The
// depacker's exit is redirected to "finish", which calls InitResident().
static const uint8_t sAmigaLibraryEntry[] =
{
	0x43, 0xfa, 0xff, 0xfa,			// lea lib_entry-4(pc),a1
	0x20, 0x08,				// move.l a0,d0
	0xe5, 0x88,				// lsl.l #2,d0
	0xb3, 0xc0,				// cmpa.l d0,a1
	0x67, 0x24,				// beq.s initialize
	0x70, 0xff,				// moveq #-1,d0
	0x4e, 0x75,				// rts
	// finish: stack holds 2nd hunk, 1st hunk, D0, A0 (segment list)
	0x22, 0x6f, 0x00, 0x04,			// movea.l 4(sp),a1 (patched: 4 or 0)
	0xd3, 0xfc, 0x12, 0x34, 0x56, 0x78,	// adda.l #Resident offset,a1 (patched)
	0x22, 0x2f, 0x00, 0x0c,			// move.l 12(sp),d1
	0x4f, 0xef, 0x00, 0x10,			// lea 16(sp),sp
	0x2c, 0x78, 0x00, 0x04,			// movea.l 4.w,a6
	0x4e, 0xae, 0xff, 0x9a,			// jsr _LVOInitResident(a6)
	0x4c, 0xdf, 0x7c, 0xfc,			// movem.l (sp)+,d2-d7/a2-a6
	0x4e, 0x75,				// rts
	// initialize:
	0x48, 0xe7, 0x3f, 0x3e,			// movem.l d2-d7/a2-a6,-(sp)
	// depacker follows
};
static const int kLibraryFinish = 0x10;
static const int kLibrarySlotPatch = 0x12;
static const int kLibraryOffsetPatch = 0x16;

static void WriteWord(uint8_t* data, int value)
{
	data[0] = uint16_t(value) >> 8;
	data[1] = uint16_t(value) & 255;
}

static int ReadWord(const uint8_t* data)
{
	return int16_t((data[0] << 8) | data[1]);
}

void PatchAmigaLibraryBootstrap(uint8_t* data, int residentSlot, uint32_t residentOffset)
{
	WriteWord(data + kLibrarySlotPatch, residentSlot == 0 ? 4 : 0);
	WriteWord(data + kLibraryOffsetPatch, residentOffset >> 16);
	WriteWord(data + kLibraryOffsetPatch + 2, residentOffset & 65535);
}

// Find "lea <depacker start>(pc),an" (opcode 0x41fa | an << 9).
static int FindLeaToStart(const uint8_t* code, int size, int opcode)
{
	for (int i = 0; i + 4 <= size; i += 2)
		if (ReadWord(code + i) == int16_t(opcode) && ReadWord(code + i + 2) == -(i + 2))
			return i;
	return -1;
}

// Prepend the library prefix to an Amiga depacker. Both segment-list LEAs
// must keep addressing the start of the hunk, and the final register
// restore and jump is replaced by a branch to "finish".
static bool BuildLibraryBootstrap(const Bootstrap& source, std::vector<uint8_t>& data)
{
	static const uint8_t sExit[] = { 0x4c, 0xdf, 0x03, 0x00, 0x4c, 0xdf, 0x01, 0x01, 0x4e, 0xd1, 'L', 'P', 'K', '!' };
	const uint8_t* code = source.data;
	const int size = int(source.size);
	if (size < 4 || ReadWord(code) != 0x48e7 || ReadWord(code + 2) != int16_t(0x8080))
		return false;	// movem.l d0/a0,-(sp)
	const int leaA6 = FindLeaToStart(code, size, 0x4dfa);
	const int leaA5 = FindLeaToStart(code, size, 0x4bfa);
	int exit = -1;
	for (int i = 0; i + int(sizeof(sExit)) <= size; i += 2)
		if (0 == memcmp(code + i, sExit, sizeof(sExit)))
			exit = i;
	if (leaA6 < 0 || leaA5 < 0 || exit < 0)
		return false;

	const int prefix = int(sizeof(sAmigaLibraryEntry));
	data.assign(sAmigaLibraryEntry, sAmigaLibraryEntry + prefix);
	data.insert(data.end(), code, code + size);
	uint8_t* body = data.data() + prefix;
	WriteWord(body + leaA6 + 2, -(prefix + leaA6 + 2));
	WriteWord(body + leaA5 + 2, -(prefix + leaA5 + 2));
	WriteWord(body + exit, 0x6000);		// bra.w finish
	WriteWord(body + exit + 2, kLibraryFinish - (prefix + exit + 2));
	return true;
}

static const int kBootstrapCount = sizeof(sBootstraps) / sizeof(sBootstraps[0]);

struct LibraryBootstraps
{
	Bootstrap entries[kBootstrapCount] = {};
	std::vector<uint8_t> data[kBootstrapCount];

	LibraryBootstraps()
	{
		for (int i = 0; i < kBootstrapCount; i++)
		{
			if ((sBootstraps[i].platform != eAmiga) || sBootstraps[i].flash || sBootstraps[i].text)
				continue;
			if (!BuildLibraryBootstrap(sBootstraps[i], data[i]))
				continue;
			entries[i] = sBootstraps[i];
			entries[i].data = data[i].data();
			entries[i].size = uint32_t(data[i].size());
		}
	}
};

static const Bootstrap* GetLibraryBootstrap(const Bootstrap* source)
{
	static const LibraryBootstraps table;	// thread-safe initialization
	const Bootstrap* entry = &table.entries[source - sBootstraps];
	if (!entry->data)
	{
		printf("ERROR: Unexpected Amiga bootstrap layout for -library\n");
		return nullptr;
	}
	return entry;
}

const Bootstrap* GetRightBootstrap(Platform_e platform, ePackingAlgorithm_t algo, bool flash, bool text, bool library)
{
	if (library && (platform != eAmiga || flash || text))
		return nullptr;
	if (Platform_e::eData == platform)
		return &sDataBootstrap;

	const int kCount = sizeof(sBootstraps) / sizeof(sBootstraps[0]);
	const Bootstrap* it = sBootstraps;
	for (int i=0;i<kCount;i++)
	{
		if ((it->platform == platform) &&
			(it->algo == algo) &&
			(it->flash == flash) &&
			(it->text == text))
		{
			return library ? GetLibraryBootstrap(it) : it;
		}
		it++;
	}
	printf("ERROR: No bootstrap found!\n");
	return nullptr;
}

bool IsLPackerExecutable(const uint8_t* data, int size, Platform_e platform)
{

	static const int kSignatureSize = 12;

	static const uint8_t sAtariSignature[kSignatureSize] = { 0x3F, 0x20, 0x51, 0xC8, 0xFF, 0xFC, 0x4E, 0xD7, 0x4C, 0x50, 0x4B, 0x21 };
	static const uint8_t sAmigaSignature[kSignatureSize] = { 0x03, 0x00, 0x4C, 0xDF, 0x01, 0x01, 0x4E, 0xD1, 0x4C, 0x50, 0x4B, 0x21 };
	static_assert(sizeof(sAtariSignature) == kSignatureSize);
	static_assert(sizeof(sAmigaSignature) == kSignatureSize);

	// The library prefix replaces the depacker's exit, so match the prefix
	// itself, skipping the per-library Resident slot and offset operands.
	if ((eAmiga == platform) && (size >= int(sizeof(sAmigaLibraryEntry))) &&
		(0 == memcmp(data, sAmigaLibraryEntry, kLibrarySlotPatch)) &&
		(0 == memcmp(data + kLibraryOffsetPatch + 4, sAmigaLibraryEntry + kLibraryOffsetPatch + 4,
			sizeof(sAmigaLibraryEntry) - kLibraryOffsetPatch - 4)))
		return true;

	if ((eAtari == platform) || (eAmiga == platform))
	{
		const uint8_t* sign = (eAtari == platform) ? sAtariSignature : sAmigaSignature;

		for (int i = 0; i < size - 12; i+=2)
		{
			if (0 == memcmp(data + i, sign, kSignatureSize))
				return true;
		}
	}
	return false;
}
