#include "qcommon.h"
#ifndef SINGLEPLAYER
#include "pb_engine.h"
#endif

#define MAX_VM  3

typedef struct vm_s {
	int ( *systemCall )( int *parms );
	char name[64];
#ifndef SINGLEPLAYER
	char fqpath[68];
#endif
	void            *dllHandle;
	int ( *entryPoint )( int callnum, ... );
} vm_t;

vm_t    *currentVM = NULL;
vm_t    *vm;
static vm_t vmTable[MAX_VM];

void VM_Init( void ) {
	Com_Memset( vmTable, 0, sizeof( vmTable ) );
}

int QDECL VM_DllSyscall( int arg, ... ) {
	return currentVM->systemCall( &arg );
}

vm_t *VM_Restart( vm_t *vm ) {
	char name[MAX_QPATH];
	int ( *systemCall )( int *parms );

	systemCall = vm->systemCall;
	Q_strncpyz( name, vm->name, sizeof( name ) );

	VM_Free( vm );

	return VM_Create( name, systemCall );
}

vm_t *VM_Create( const char *module, int ( *systemCalls )( int * ) ) {
	vm_t    *vm;
	int i;

	if ( !module || !module[0] || !systemCalls ) {
		Com_Error( ERR_FATAL, "\x15" "VM_Create: bad parms" );
	}

	for ( i = 0 ; i < MAX_VM ; i++ ) {
		if ( !Q_stricmp( vmTable[i].name, module ) ) {
			return &vmTable[i];
		}
	}

	for ( i = 0 ; i < MAX_VM ; i++ ) {
		if ( !vmTable[i].name[0] ) {
			break;
		}
	}

	if ( i == MAX_VM ) {
		Com_Error( ERR_FATAL, "\x15" "VM_Create: no free vm_t" );
	}

	vm = &vmTable[i];

	Q_strncpyz( vm->name, module, sizeof( vm->name ) );
	vm->systemCall = systemCalls;

#ifdef SINGLEPLAYER
	vm->dllHandle = Sys_LoadDll( module, &vm->entryPoint, VM_DllSyscall );
#else
	vm->dllHandle = Sys_LoadDll( module, vm->fqpath, &vm->entryPoint, VM_DllSyscall );
#endif
	if ( vm->dllHandle ) {
		return vm;
	}

	Sys_UnableToLoadDLLError();
	return NULL;
}

#ifndef SINGLEPLAYER
/*
==============
PbDllHandle

The module handle of a loaded game module, for PunkBuster; modName gets its path
==============
*/
void *PbDllHandle( char *modName ) {
	int i;

	for ( i = 0 ; i < MAX_VM ; i++ ) {
		if ( !_stricmp( modName, vmTable[i].name ) ) {
			strncpy( modName, vmTable[i].fqpath, 255 );
			modName[255] = 0;
			return vmTable[i].dllHandle;
		}
	}
	return NULL;
}
#endif

void VM_Free( vm_t *vm ) {
	Sys_UnloadDll( vm->dllHandle );
	Com_Memset( vm, 0, sizeof( *vm ) );
	currentVM = NULL;
}

void VM_Clear( void ) {
	int i;

	for ( i = 0 ; i < MAX_VM ; i++ ) {
		if ( vmTable[i].dllHandle ) {
			Sys_UnloadDll( vmTable[i].dllHandle );
		}
		Com_Memset( &vmTable[i], 0, sizeof( vm_t ) );
	}
	currentVM = NULL;
}

int QDECL VM_Call( vm_t *vm, int callnum, ... ) {
	vm_t    *oldVM;
	int r;

	oldVM = currentVM;
	currentVM = vm;

	r = vm->entryPoint( ( &callnum )[0], ( &callnum )[1], ( &callnum )[2], ( &callnum )[3],
						( &callnum )[4], ( &callnum )[5], ( &callnum )[6], ( &callnum )[7],
						( &callnum )[8], ( &callnum )[9], ( &callnum )[10], ( &callnum )[11],
						( &callnum )[12] );

	currentVM = oldVM;
	return r;
}
