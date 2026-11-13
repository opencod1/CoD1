#ifndef __CL_REFAPI_H__
#define __CL_REFAPI_H__

#define REF_API_VERSION     14


#include "../renderer/tr_public.h"


extern refexport_t  re;

/* The client's names for the renderer's functions. */
#define re_RegisterModel             re.RegisterModel
#define re_RegisterShader            re.RegisterShader
#define re_SetIgnorePrecacheErrors   re.SetIgnorePrecacheErrors
#define re_GetShaderName             re.GetShaderName
#define re_AddRefEntityToScene       re.AddRefEntityToScene
#define re_AddPolyToScene            re.AddPolyToScene
#define re_DrawStretchRawPtr         re.StretchRaw
#define re_UploadCinematicPtr        re.UploadCinematic
#define re_CubemapShot               re.CubemapShot
#define re_CubemapWaterShot          re.CubemapWaterShot
#define re_LocateDebugStrings        re.LocateDebugStrings
#define re_LocateDebugLines          re.LocateDebugLines
#define re_Text_Paint                re.Text_Paint
#define re_Text_ConsolePaint         re.Text_ConsolePaint

refexport_t *GetRefAPI( int apiVersion, const refimport_t *rimp );   /* renderer/tr_init.c */
void RB_UpdateColor( const float *color_allies, const float *color_axis );   /* renderer/tr_backend.c */

#endif
