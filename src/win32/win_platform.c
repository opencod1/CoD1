/*
 * win_platform.c -- timer and CPU helpers
 */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <string.h>

#include "../qcommon/qcommon.h"

unsigned int sys_timeBase;
int sys_timeBaseInit;

int Sys_Milliseconds( void ) {
	int sys_curtime;

	if ( !sys_timeBaseInit ) {
		sys_timeBase = (int) timeGetTime();
		sys_timeBaseInit = 1;
	}
	sys_curtime = (int) timeGetTime() - sys_timeBase;

	return sys_curtime;
}

#ifndef SINGLEPLAYER
/*
================
Sys_DateTimeStamp

"yyyyMMdd-HHmmss" in local time, for screenshot and demo names
================
*/
const char *Sys_DateTimeStamp( void ) {
	static char stamp[16];

	GetDateFormatA( LOCALE_SYSTEM_DEFAULT, 0, NULL, "yyyyMMdd-", stamp, 10 );
	GetTimeFormatA( LOCALE_SYSTEM_DEFAULT, 0, NULL, "HHmmss", stamp + 9, 7 );
	return stamp;
}
#endif

int tmp;   /* for fastftol */

int fastftol( float f ) {
	__asm fld   f
	__asm fistp tmp
	return tmp;
}

void Sys_SnapVector( float *v ) {
	int   i;
	float f;

	f = *v;
	__asm fld   f
	__asm fistp i
	*v = i;
	v++;
	f = *v;
	__asm fld   f
	__asm fistp i
	*v = i;
	v++;
	f = *v;
	__asm fld   f
	__asm fistp i
	*v = i;
}

/* disable all optimizations */
#pragma optimize( "", off )

void CPUID( int func, unsigned int *regs ) {
	unsigned int regEAX, regEBX, regECX, regEDX;

	__asm pusha
	__asm mov eax, func
	__asm _emit 0x0F
	__asm _emit 0xA2
	__asm mov regEAX, eax
	__asm mov regEBX, ebx
	__asm mov regECX, ecx
	__asm mov regEDX, edx
	__asm popa

	regs[0] = regEAX;
	regs[1] = regEBX;
	regs[2] = regECX;
	regs[3] = regEDX;
}

/* the ID bit of EFLAGS can only be changed if there is a CPUID instruction */
int IsPentium( void ) {
	__asm {
		pushfd
		pop  eax
		test eax, 200000h
		jz   set21
		and  eax, 0FFDFFFFFh
		push eax
		popfd
		pushfd
		pop  eax
		test eax, 200000h
		jz   good
		jmp  err
set21:
		or   eax, 200000h
		push eax
		popfd
		pushfd
		pop  eax
		test eax, 200000h
		jnz  good
		jmp  err
	}

err:
	return 0;
good:
	return 1;
}

int Is3DNOW( void ) {
	unsigned int regs[4];
	char         pstring[16];

	CPUID( 0, (unsigned int *)pstring );

	CPUID( 0x80000000, regs );
	if ( regs[0] < 0x80000000u ) {
		return 0;
	}

	CPUID( 0x80000001, regs );
	if ( regs[3] & 0x80000000u ) {
		return 1;
	}
	return 0;
}

int IsKNI( void ) {
	unsigned int regs[4];

	CPUID( 1, regs );
	if ( regs[3] & 0x02000000u ) {
		return 1;
	}
	return 0;
}

int IsMMX( void ) {
	unsigned int regs[4];

	CPUID( 1, regs );
	if ( regs[3] & 0x00800000u ) {
		return 1;
	}
	return 0;
}

int Sys_GetProcessorId( void ) {
	if ( !IsPentium() ) {
		return 32;
	}
	if ( !IsMMX() ) {
		return 33;
	}
	if ( Is3DNOW() ) {
		return 48;
	}
	if ( IsKNI() ) {
		return 35;
	}
	return 34;
}

#pragma optimize( "", on )

char *Sys_GetCurrentUser( void ) {
	static char s_userName[1024];
	DWORD       size;

	size = sizeof( s_userName );
	if ( !GetUserNameA( s_userName, &size ) ) {
		strcpy( s_userName, "player" );
	}
	if ( !s_userName[0] ) {
		strcpy( s_userName, "player" );
	}
	return s_userName;
}
