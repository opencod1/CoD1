/*
 * FxUtil.h -- FxUtil.cpp's interface: starting, running and stopping the effects
 * system, and the FX_Add* calls that create one primitive each.
 */
#if !defined(FX_PRIMITIVES_H_INC)
	#include "FxPrimitives.h"
#endif

#ifndef FX_UTIL_H_INC
#define FX_UTIL_H_INC

char FX_Free( bool templates );
int FX_Init();
void FX_Add();
void FX_Stop();
int FX_ActiveFx();

CParticle *FX_AddParticle( CFxBoltFramePtr &bolt, vec3_t org, vec3_t vel, vec3_t accel, bool useSize2, float size1, float size2, float sizeParm, float size2Start, float size2End, float size2Parm, float alpha1, float alpha2, float alphaParm, vec3_t sRGB, vec3_t eRGB, float rgbParm, float rotation, float rotationDelta, vec3_t min, vec3_t max, float elasticity, int deathID, int impactID, int killTime, int shader, int flags );
CLine *FX_AddLine(
		CFxBoltFramePtr &bolt,
		vec3_t start,
		vec3_t end,
		float size1,
		float size2,
		float sizeParm,
		float alpha1,
		float alpha2,
		float alphaParm,
		vec3_t sRGB,
		vec3_t eRGB,
		float rgbParm,
		int killTime,
		int shader,
		int flags);
CElectricity *FX_AddElectricity( CFxBoltFramePtr &bolt, vec3_t start, vec3_t end, float size1, float size2, float sizeParm, float alpha1, float alpha2, float alphaParm, vec3_t sRGB, vec3_t eRGB, float rgbParm, float chaos, int killTime, int shader, int flags );
CTail *FX_AddTail(
		CFxBoltFramePtr &bolt,
		vec3_t org,
		vec3_t vel,
		vec3_t accel,
		float size1,
		float size2,
		float sizeParm,
		float length1,
		float length2,
		float lengthParm,
		float alpha1,
		float alpha2,
		float alphaParm,
		vec3_t sRGB,
		vec3_t eRGB,
		float rgbParm,
		vec3_t min,
		vec3_t max,
		float elasticity,
		int deathID,
		int impactID,
		int killTime,
		int shader,
		int flags);
CCylinder *FX_AddCylinder( CFxBoltFramePtr &bolt, vec3_t start, vec3_t normal, float size1s, float size1e, float size1Parm, float size2s, float size2e, float size2Parm, float length1, float length2, float lengthParm, float alpha1, float alpha2, float alphaParm, vec3_t rgb1, vec3_t rgb2, float rgbParm, int killTime, int shader, int flags );
CEmitter *FX_AddEmitter( CFxBoltFramePtr &bolt, vec3_t org, vec3_t vel, vec3_t accel, float size1, float size2, float sizeParm, float alpha1, float alpha2, float alphaParm, vec3_t rgb1, vec3_t rgb2, float rgbParm, vec3_t angs, vec3_t deltaAngs, vec3_t min, vec3_t max, float elasticity, int deathID, int impactID, int emitterID, float density, float variance, int killTime, DObj *model, int flags );
CLight *FX_AddLight( CFxBoltFramePtr &bolt, vec3_t org, float size1, float size2, float sizeParm, vec3_t rgb1, vec3_t rgb2, float rgbParm, int killTime, int flags );
COrientedParticle *FX_AddOrientedParticle( CFxBoltFramePtr &bolt, vec3_t norm, vec3_t org, vec3_t vel, vec3_t accel, bool useSize2, float size1, float size2, float sizeParm, float size2Start, float size2End, float size2Parm, float alpha1, float alpha2, float alphaParm, vec3_t rgb1, vec3_t rgb2, float rgbParm, float rotation, float rotationDelta, vec3_t min, vec3_t max, float bounce, int deathID, int impactID, int killTime, int shader, int flags );
CPoly *FX_AddPoly( const float (*st)[2], const float (*verts)[3], int numVerts, const float *vel, const float *accel, float alphaStart, float alphaEnd, float alphaParm, const float *rgbStart, const float *rgbEnd, float rgbParm, const float *rotationDelta, float elasticity, int motionDelay, int killTime, int shader, int flags );
CFlash *FX_AddFlash( vec3_t origin, vec3_t sRGB, vec3_t eRGB, float rgbParm, int killTime, int shader, int flags );

bool FX_GetBoneOrientation( const SFxBoltInfo *bolt, orientation_t *out );

#endif // FX_UTIL_H_INC
