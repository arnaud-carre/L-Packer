//--------------------------------------------------------------------
//		L-Packer
//		Amiga & Atari executable packer
//		Written by Arnaud Carré aka Leonard/Oxygene (@leonard_coder)
//		https://github.com/arnaud-carre/L-Packer
//--------------------------------------------------------------------
				
#include <stdio.h>
#include <string.h>		// memcmp
#include "bootstrap.h"
#include "bootstrap_data_gen.h"

static const Bootstrap sDataBootstrap =
{
	eAtari, kLz4, true, false, nullptr, 3 * 4		// dummy kLz4 and 12 bytes header for data mode
};

const Bootstrap* GetRightBootstrap(Platform_e platform, ePackingAlgorithm_t algo, bool flash, bool text)
{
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
			return it;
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
