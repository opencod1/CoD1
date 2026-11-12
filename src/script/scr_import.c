#include "scr_local.h"


scrImport_t scrImport;

enum {
	SCR_EXP_GetBool,
	SCR_EXP_GetInt,
	SCR_EXP_GetAnim,
	SCR_EXP_GetAnimTree,
	SCR_EXP_GetFloat,
	SCR_EXP_GetString,
	SCR_EXP_GetConstString,
	SCR_EXP_GetDebugString,
	SCR_EXP_GetIString,
	SCR_EXP_GetConstIString,
	SCR_EXP_GetVector,
	SCR_EXP_GetFunc,
	SCR_EXP_GetType,
	SCR_EXP_GetPointerType,
	SCR_EXP_GetEntityNum,
	SCR_EXP_GetNumParam,
	SCR_EXP_AddBool,
	SCR_EXP_AddInt,
	SCR_EXP_AddFloat,
	SCR_EXP_AddAnim,
	SCR_EXP_AddUndefined,
	SCR_EXP_AddEntityNum,
	SCR_EXP_AddStruct,
	SCR_EXP_AddString,
	SCR_EXP_AddIString,
	SCR_EXP_AddConstString,
	SCR_EXP_AddVector,
	SCR_EXP_AddObject,
	SCR_EXP_AddArray,
	SCR_EXP_AddArrayStringIndexed,
	SCR_EXP_MakeArray,
	SCR_EXP_BeginLoadScripts,
	SCR_EXP_BeginLoadAnimTrees,
	SCR_EXP_EndLoadScripts,
	SCR_EXP_EndLoadAnimTrees,
	SCR_EXP_PrecacheAnimTrees,
	SCR_EXP_FreeScripts,
	SCR_EXP_FreeGameVariable,
	SCR_EXP_ShutdownSystem,
	SCR_EXP_IsSystemActive,
	SCR_EXP_AddExecThread,
	SCR_EXP_AddExecEntThreadNum,
	SCR_EXP_ExecThread,
	SCR_EXP_ExecEntThreadNum,
	SCR_EXP_IsThreadAlive,
	SCR_EXP_Error,
	SCR_EXP_ErrorWithDialogMessage,
	SCR_EXP_ParamError,
	SCR_EXP_ObjectError,
	SCR_EXP_SetDynamicEntityField,
	SCR_EXP_FreeEntityNum,
	SCR_EXP_GetEntityId,
	SCR_EXP_SetClassMap,
	SCR_EXP_RemoveClassMap,
	SCR_EXP_Reserved1,
	SCR_EXP_Reserved2,
	SCR_EXP_AddClassField,
	SCR_EXP_AddFields,
	SCR_EXP_FindField,
	SCR_EXP_GetOffset,
	SCR_EXP_CopyEntityNum,
	SCR_EXP_Init,
	SCR_EXP_Shutdown,
	SCR_EXP_Abort,
	SCR_EXP_SetLoading,
	SCR_EXP_InitSystem,
	SCR_EXP_AllocGameVariable,
	SCR_EXP_GetChecksum,
	SCR_EXP_HasSourceFiles,
	SCR_EXP_SaveSource,
	SCR_EXP_LoadSource,
	SCR_EXP_SkipSource,
	SCR_EXP_SavePre,
	SCR_EXP_SavePost,
	SCR_EXP_SaveShutdown,
	SCR_EXP_Reserved3,
	SCR_EXP_LoadPre,
	SCR_EXP_LoadShutdown,
	SCR_EXP_Reserved4,
	SCR_EXP_LoadScript,
	SCR_EXP_FindAnimTree,
	SCR_EXP_FindAnim,
	SCR_EXP_GetFunctionHandle,
	SCR_EXP_FreeThread,
	SCR_EXP_ConvertThreadToSave,
	SCR_EXP_ConvertThreadFromLoad,
	SCR_EXP_SetString,
	SCR_EXP_AllocString,
	SCR_EXP_NotifyNum,
	SCR_EXP_NotifyId,
	SCR_EXP_SL_ConvertToString,
	SCR_EXP_SL_GetString,
	SCR_EXP_SL_GetLowercaseString,
	SCR_EXP_SL_FindLowercaseString,
	SCR_EXP_CreateCanonicalFilename,
	SCR_EXP_SetTime,
	SCR_EXP_RunCurrentThreads,
	SCR_EXP_ResetTimeout,
	SCR_EXP_GetAnimsIndex,
	SCR_EXP_GetAnims,
	SCR_EXP_MT_Alloc,
	SCR_EXP_MT_Free,

	SCR_EXP_COUNT
};

typedef void ( *scrExportFn_t )( void );

static scrExportFn_t scrExports[SCR_EXP_COUNT];


void *Scr_GetFunction( const char **name, int *developerOnly ) {
	return (void *)scrImport.GetFunction( name, developerOnly );
}

void *Scr_GetMethod( const char **name, int *developerOnly ) {
	return (void *)scrImport.GetMethod( name, developerOnly );
}

void Scr_SetObjectField( int classnum, int entnum, int offset ) {
	scrImport.SetObjectField( classnum, entnum, offset );
}

void Scr_GetObjectField( int classnum, int entnum, int offset ) {
	scrImport.GetObjectField( classnum, entnum, offset );
}

int Scr_LoadRead( int len ) {
	return scrImport.LoadRead( len );
}

void *Scr_NearHook( const void *gameCallbacks ) {
	if ( gameCallbacks ) {
		scrImport = *(const scrImport_t *)gameCallbacks;
	}

	scrExports[SCR_EXP_GetBool]                 = (scrExportFn_t)Scr_GetBool;
	scrExports[SCR_EXP_GetInt]                  = (scrExportFn_t)Scr_GetInt;
	scrExports[SCR_EXP_GetAnim]                 = (scrExportFn_t)Scr_GetAnim;
	scrExports[SCR_EXP_GetAnimTree]             = (scrExportFn_t)Scr_GetAnimTree;
	scrExports[SCR_EXP_GetFloat]                = (scrExportFn_t)Scr_GetFloat;
	scrExports[SCR_EXP_GetString]               = (scrExportFn_t)Scr_GetString;
	scrExports[SCR_EXP_GetConstString]          = (scrExportFn_t)Scr_GetConstString;
	scrExports[SCR_EXP_GetDebugString]          = (scrExportFn_t)Scr_GetDebugString;
	scrExports[SCR_EXP_GetIString]              = (scrExportFn_t)Scr_GetIString;
	scrExports[SCR_EXP_GetConstIString]         = (scrExportFn_t)Scr_GetConstIString;
	scrExports[SCR_EXP_GetVector]               = (scrExportFn_t)Scr_GetVector;
	scrExports[SCR_EXP_GetFunc]                 = (scrExportFn_t)Scr_GetFunc;
	scrExports[SCR_EXP_GetEntityNum]            = (scrExportFn_t)Scr_GetEntityNum;
	scrExports[SCR_EXP_GetType]                 = (scrExportFn_t)Scr_GetType;
	scrExports[SCR_EXP_GetPointerType]          = (scrExportFn_t)Scr_GetPointerType;
	scrExports[SCR_EXP_GetNumParam]             = (scrExportFn_t)Scr_GetNumParam;

	scrExports[SCR_EXP_AddBool]                 = (scrExportFn_t)Scr_AddBool;
	scrExports[SCR_EXP_AddInt]                  = (scrExportFn_t)Scr_AddInt;
	scrExports[SCR_EXP_AddFloat]                = (scrExportFn_t)Scr_AddFloat;
	scrExports[SCR_EXP_AddAnim]                 = (scrExportFn_t)Scr_AddAnim;
	scrExports[SCR_EXP_AddUndefined]            = (scrExportFn_t)Scr_AddUndefined;
	scrExports[SCR_EXP_AddEntityNum]            = (scrExportFn_t)Scr_AddEntityNum;
	scrExports[SCR_EXP_AddStruct]               = (scrExportFn_t)Scr_AddStruct;
	scrExports[SCR_EXP_AddString]               = (scrExportFn_t)Scr_AddString;
	scrExports[SCR_EXP_AddIString]              = (scrExportFn_t)Scr_AddIString;
	scrExports[SCR_EXP_AddConstString]          = (scrExportFn_t)Scr_AddConstString;
	scrExports[SCR_EXP_AddVector]               = (scrExportFn_t)Scr_AddVector;
	scrExports[SCR_EXP_AddObject]               = (scrExportFn_t)Scr_AddObject;
	scrExports[SCR_EXP_MakeArray]               = (scrExportFn_t)Scr_MakeArray;
	scrExports[SCR_EXP_AddArray]                = (scrExportFn_t)Scr_AddArray;
	scrExports[SCR_EXP_AddArrayStringIndexed]   = (scrExportFn_t)Scr_AddArrayStringIndexed;

	scrExports[SCR_EXP_Error]                   = (scrExportFn_t)Scr_Error;
	scrExports[SCR_EXP_ErrorWithDialogMessage]  = (scrExportFn_t)Scr_ErrorWithDialogMessage;
	scrExports[SCR_EXP_ParamError]              = (scrExportFn_t)Scr_ParamError;
	scrExports[SCR_EXP_ObjectError]             = (scrExportFn_t)Scr_ObjectError;

	scrExports[SCR_EXP_SetDynamicEntityField]   = (scrExportFn_t)Scr_SetDynamicEntityField;
	scrExports[SCR_EXP_FreeEntityNum]           = (scrExportFn_t)Scr_FreeEntityNum;
	scrExports[SCR_EXP_GetEntityId]             = (scrExportFn_t)Scr_GetEntityId;
	scrExports[SCR_EXP_SetClassMap]             = (scrExportFn_t)Scr_SetClassMap;
	scrExports[SCR_EXP_RemoveClassMap]          = (scrExportFn_t)Scr_RemoveClassMap;
	scrExports[SCR_EXP_AddClassField]           = (scrExportFn_t)Scr_AddClassField;
	scrExports[SCR_EXP_AddFields]               = (scrExportFn_t)Scr_AddFields;
	scrExports[SCR_EXP_FindField]               = (scrExportFn_t)Scr_FindField;
	scrExports[SCR_EXP_GetOffset]               = (scrExportFn_t)Scr_GetOffset;
	scrExports[SCR_EXP_CopyEntityNum]           = (scrExportFn_t)Scr_CopyEntityNum;

	scrExports[SCR_EXP_Init]                    = (scrExportFn_t)Scr_Init;
	scrExports[SCR_EXP_Shutdown]                = (scrExportFn_t)Scr_Shutdown;
	scrExports[SCR_EXP_Abort]                   = (scrExportFn_t)Scr_Abort;
	scrExports[SCR_EXP_SetLoading]              = (scrExportFn_t)Scr_SetLoading;
	scrExports[SCR_EXP_InitSystem]              = (scrExportFn_t)Scr_InitSystem;
	scrExports[SCR_EXP_AllocGameVariable]       = (scrExportFn_t)Scr_AllocGameVariable;
	scrExports[SCR_EXP_GetChecksum]             = (scrExportFn_t)Scr_GetChecksum;

	scrExports[SCR_EXP_HasSourceFiles]          = (scrExportFn_t)Scr_HasSourceFiles;
	scrExports[SCR_EXP_SaveSource]              = (scrExportFn_t)Scr_SaveSource;
	scrExports[SCR_EXP_LoadSource]              = (scrExportFn_t)Scr_LoadSource;
	scrExports[SCR_EXP_SkipSource]              = (scrExportFn_t)Scr_SkipSource;
	scrExports[SCR_EXP_SavePre]                 = (scrExportFn_t)Scr_SavePre;
	scrExports[SCR_EXP_SavePost]                = (scrExportFn_t)Scr_SavePost;
	scrExports[SCR_EXP_SaveShutdown]            = (scrExportFn_t)Scr_SaveShutdown;
	scrExports[SCR_EXP_LoadPre]                 = (scrExportFn_t)Scr_LoadPre;
	scrExports[SCR_EXP_LoadShutdown]            = (scrExportFn_t)Scr_LoadShutdown;

	scrExports[SCR_EXP_LoadScript]              = (scrExportFn_t)Scr_LoadScript;
	scrExports[SCR_EXP_FindAnimTree]            = (scrExportFn_t)Scr_FindAnimTree;
	scrExports[SCR_EXP_FindAnim]                = (scrExportFn_t)Scr_FindAnim;
	scrExports[SCR_EXP_GetFunctionHandle]       = (scrExportFn_t)Scr_GetFunctionHandle;

	scrExports[SCR_EXP_ExecThread]              = (scrExportFn_t)Scr_ExecThread;
	scrExports[SCR_EXP_ExecEntThreadNum]        = (scrExportFn_t)Scr_ExecEntThreadNum;
	scrExports[SCR_EXP_IsThreadAlive]           = (scrExportFn_t)Scr_IsThreadAlive;

	scrExports[SCR_EXP_BeginLoadScripts]        = (scrExportFn_t)Scr_BeginLoadScripts;
	scrExports[SCR_EXP_BeginLoadAnimTrees]      = (scrExportFn_t)Scr_BeginLoadAnimTrees;
	scrExports[SCR_EXP_EndLoadScripts]          = (scrExportFn_t)Scr_EndLoadScripts;
	scrExports[SCR_EXP_EndLoadAnimTrees]        = (scrExportFn_t)Scr_EndLoadAnimTrees;
	scrExports[SCR_EXP_PrecacheAnimTrees]       = (scrExportFn_t)Scr_PrecacheAnimTrees;
	scrExports[SCR_EXP_FreeScripts]             = (scrExportFn_t)Scr_FreeScripts;
	scrExports[SCR_EXP_FreeGameVariable]        = (scrExportFn_t)Scr_FreeGameVariable;
	scrExports[SCR_EXP_ShutdownSystem]          = (scrExportFn_t)Scr_ShutdownSystem;
	scrExports[SCR_EXP_IsSystemActive]          = (scrExportFn_t)Scr_IsSystemActive;
	scrExports[SCR_EXP_AddExecThread]           = (scrExportFn_t)Scr_AddExecThread;
	scrExports[SCR_EXP_AddExecEntThreadNum]     = (scrExportFn_t)Scr_AddExecEntThreadNum;

	scrExports[SCR_EXP_FreeThread]              = (scrExportFn_t)Scr_FreeThread;
	scrExports[SCR_EXP_ConvertThreadToSave]     = (scrExportFn_t)Scr_ConvertThreadToSave;
	scrExports[SCR_EXP_ConvertThreadFromLoad]   = (scrExportFn_t)Scr_ConvertThreadFromLoad;

	scrExports[SCR_EXP_SetString]               = (scrExportFn_t)Scr_SetString;
	scrExports[SCR_EXP_AllocString]             = (scrExportFn_t)Scr_AllocString;
	scrExports[SCR_EXP_NotifyNum]               = (scrExportFn_t)Scr_NotifyNum;
	scrExports[SCR_EXP_NotifyId]                = (scrExportFn_t)Scr_NotifyId;

	scrExports[SCR_EXP_SL_ConvertToString]      = (scrExportFn_t)SL_ConvertToString;
	scrExports[SCR_EXP_SL_GetString]            = (scrExportFn_t)SL_GetString;
	scrExports[SCR_EXP_SL_GetLowercaseString]   = (scrExportFn_t)SL_GetLowercaseString;
	scrExports[SCR_EXP_SL_FindLowercaseString]  = (scrExportFn_t)SL_FindLowercaseString;
	scrExports[SCR_EXP_CreateCanonicalFilename] = (scrExportFn_t)Scr_CreateCanonicalFilename;

	scrExports[SCR_EXP_SetTime]                 = (scrExportFn_t)Scr_SetTime;
	scrExports[SCR_EXP_RunCurrentThreads]       = (scrExportFn_t)Scr_RunCurrentThreads;
	scrExports[SCR_EXP_ResetTimeout]            = (scrExportFn_t)Scr_ResetTimeout;
	scrExports[SCR_EXP_GetAnimsIndex]           = (scrExportFn_t)Scr_GetAnimsIndex;
	scrExports[SCR_EXP_GetAnims]                = (scrExportFn_t)Scr_GetAnims;

	scrExports[SCR_EXP_MT_Alloc]                = (scrExportFn_t)MT_Alloc;
	scrExports[SCR_EXP_MT_Free]                 = (scrExportFn_t)MT_Free;

	return (void *)&scrExports[0];
}
