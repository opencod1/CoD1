// actor_turret.cpp -- the AIS_TURRET state: an actor manning a turret

#include "g_local.h"

/*
=================
Actor_Turret_Start
=================
*/
ai_state_t __fastcall Actor_Turret_Start( actor_t *self, ai_state_t ePrevState ) {
	gentity_t *pTurret;
	turretInfo_t *pTurretInfo;

	pTurret = self->pTurret;
	if ( !pTurret || pTurret->active || !G_EntLinkTo( self->ent, pTurret, "" ) ) {
		return self->sentient->pEnemy ? AIS_EXPOSED : AIS_NONCOMBAT;
	}

	pTurret->active = qtrue;
	pTurret->r.ownerNum = self->ent->s.number;
	if ( Scr_IsSystemActive( 1 ) ) {
		Scr_Notify( pTurret, scr_const.turretownerchange, 0 );
	}
	turret_ClearTargetEnt( pTurret );

	pTurretInfo = pTurret->pTurretInfo;
	pTurretInfo->flags = ( pTurretInfo->flags & ~0x1e8 ) | 0x100;
	pTurretInfo->arcmin[1] = pTurretInfo->initialYawMin;
	pTurretInfo->arcmax[1] = pTurretInfo->initialYawMax;
	Actor_CanAttackAll( self );
	if ( ePrevState != AIS_PAIN ) {
		pTurretInfo->flags &= ~0x10;
		pTurretInfo->targetSentient = NULL;
	}
	Actor_ClearPath( self );
	return AIS_INVALID;
}

/*
=================
Actor_DetachTurret

Gets off the turret, back onto whatever the turret is linked to
=================
*/
void Actor_DetachTurret( actor_t *self ) {
	gentity_t *pTurret;
	const char *tagName;

	pTurret = self->pTurret;
	pTurret->active = qfalse;
	pTurret->r.ownerNum = ENTITYNUM_NONE;
	if ( Scr_IsSystemActive( 1 ) ) {
		Scr_Notify( pTurret, scr_const.turretownerchange, 0 );
	}

	if ( self->ent->tagInfo && self->ent->tagInfo->parent == pTurret ) {
		if ( !pTurret->tagInfo ) {
			G_EntUnlink( self->ent );
			pTurret->pTurretInfo->flags &= ~0x200;
			return;
		}
		if ( pTurret->tagInfo->name ) {
			tagName = SL_ConvertToString( pTurret->tagInfo->name );
		} else {
			tagName = "";
		}
		G_EntLinkTo( self->ent, pTurret->tagInfo->parent, tagName );
	}
	pTurret->pTurretInfo->flags &= ~0x200;
}

/*
=================
Actor_Turret_Finish
=================
*/
void __fastcall Actor_Turret_Finish( actor_t *self, ai_state_t eNextState ) {
	if ( Actor_IsUsingTurret( self ) ) {
		Actor_DetachTurret( self );
	}
}

// the offset between the gunner's pose and where the turret anims put him, eased out
#define TURRET_ORIGIN_ERROR( pTurretInfo )  ( ( pTurretInfo )->originError )
#define TURRET_ANGLES_ERROR( pTurretInfo )  ( ( pTurretInfo )->anglesError )

// eases anim of Actor_Turret_PostThink's tree toward goal
#define TURRET_SET_ANIM_WEIGHT( anim, goal ) { \
	float fRate, fGoalTime; \
	fRate = (float)fabs( trap_XAnimGetWeight( tree, anim ) - ( goal ) ) * 20.0f; \
	if ( fRate != 0 ) { \
		fGoalTime = 1.0f / fRate; \
	} else { \
		fGoalTime = 0; \
	} \
	trap_XAnimSetGoalWeight( tree, anim, goal, fGoalTime, 1.0f, 0, 0 ); \
}

/*
=================
Actor_Turret_PostThink

Blends the gunner's turret anims to the turret's aim and moves him with them
=================
*/
static int __stdcall Actor_Turret_PostThink( actor_t *self ) {
	gentity_t *pTurret;
	gentity_t *ent;
	gentity_t *pHit;
	turretInfo_t *pTurretInfo;
	weaponFileInfo_t *weapDef;
	float *tagMat;
	float *tagAim;
	XAnimTree *tree;
	scr_anim_t turretAnim;
	scr_anim_t childAnim;
	scr_anim_t yawAnim;
	scr_anim_t yawAnim2;
	scr_anim_t prevChildAnim;
	scr_anim_t prevYawAnim;
	int numChildren;
	int numYawChildren;
	int i;
	int index;
	int prevIndex;
	float fYaw;
	float fHeight;
	float fPrevHeight;
	float fIndex;
	float fFrac;
	float fPrevFrac;
	float fHeightFrac;
	float fDot;
	float fAngle;
	float vRot[2];
	vec3_t vTrans;
	float vDelta[2];
	float vDesired[2];
	vec3_t axis[4];
	vec3_t turretAxis[4];
	vec3_t worldAxis[4];
	vec3_t origin;
	vec3_t angles;

	pTurret = self->pTurret;
	ent = self->ent;
	tagMat = G_DObjGetLocalTagMatrix( pTurret, "tag_weapon" );
	if ( !tagMat ) {
		Com_Printf( "WARNING: aborting turret behavior since 'tag_weapon' does not exist\n" );
		Actor_StopUseTurret( self );
		Actor_SetState( self, self->sentient->pEnemy ? AIS_EXPOSED : AIS_NONCOMBAT );
		return 1;
	}

	Actor_UpdateAnimScript( self, qfalse );
	turretAnim = self->turretAnim;
	if ( !turretAnim.tree ) {
		Com_Printf( "WARNING: aborting turret behavior since no turret animation specified\n" );
		Actor_StopUseTurret( self );
		Actor_SetState( self, self->sentient->pEnemy ? AIS_EXPOSED : AIS_NONCOMBAT );
		return 1;
	}

	weapDef = bg_weaponInfo[pTurret->s.weapon];
	fYaw = vectosignedyaw( tagMat );
	fHeight = ent->tagInfo->axis[3][2] - tagMat[14];
	tree = G_GetActorAnimTree( self );
	trap_XAnimClearTreeGoalWeightsStrict( tree, turretAnim, 0 );
	numChildren = trap_XAnimGetNumChildren( turretAnim );
	fPrevHeight = 0;
	fPrevFrac = 0;
	prevIndex = 0;
	yawAnim2.index = 0;
	yawAnim2.tree = 0;
	if ( !numChildren ) {
		Com_Error( ERR_DROP, "\x15" "anim '%s' has no children", trap_XAnimGetAnimName( turretAnim ) );
	}

	// each child is a pitch: blend its yaw children to the turret's yaw and
	// find the two pitches the gunner's height falls between
	i = 0;
	do {
		childAnim = trap_XAnimGetChildAt( turretAnim, i );
		trap_XAnimSetGoalWeight( tree, childAnim, 1.0f, 1.0f, 1.0f, 0, 0 );
		numYawChildren = trap_XAnimGetNumChildren( childAnim );
		if ( !numYawChildren ) {
			Com_Error( ERR_DROP, "\x15" "anim '%s' has no children", trap_XAnimGetAnimName( childAnim ) );
		}

		fIndex = numYawChildren * 0.5f - fYaw / weapDef->animHorRotateInc;
		if ( fIndex < 0 ) {
			fIndex = 0;
		} else if ( fIndex >= numYawChildren - 1 ) {
			fIndex = numYawChildren - 1;
		}
		index = (int)fIndex;
		fFrac = fIndex - index;

		yawAnim = trap_XAnimGetChildAt( childAnim, index );
		trap_XAnimSetGoalWeight( tree, yawAnim, 1.0f - fFrac, 1.0f, 1.0f, 0, 0 );
		if ( fFrac != 0 ) {
			yawAnim2 = trap_XAnimGetChildAt( childAnim, index + 1 );
			trap_XAnimSetGoalWeight( tree, yawAnim2, fFrac, 1.0f, 1.0f, 0, 0 );
		}

		trap_XAnimCalcAbsDelta( tree, childAnim, vRot, vTrans );
		if ( vTrans[2] >= fHeight ) {
			break;
		}
		fPrevHeight = vTrans[2];
		prevIndex = index;
		fPrevFrac = fFrac;
		i++;
	} while ( i < numChildren );

	trap_XAnimClearTreeGoalWeightsStrict( tree, turretAnim, 0 );
	TURRET_SET_ANIM_WEIGHT( yawAnim, 1.0f - fFrac );
	if ( fFrac != 0 ) {
		TURRET_SET_ANIM_WEIGHT( yawAnim2, fFrac );
	}

	pTurretInfo = pTurret->pTurretInfo;
	if ( i && i != numChildren ) {
		// inside the anims' range again: ease the pitch cap back out to the arc
		if ( ( pTurretInfo->flags & 0x20 ) && !TURRET_ORIGIN_ERROR( pTurretInfo )[0]
			 && !TURRET_ORIGIN_ERROR( pTurretInfo )[1] && !TURRET_ORIGIN_ERROR( pTurretInfo )[2] ) {
			if ( pTurretInfo->flags & 0x200 ) {
				if ( pTurretInfo->flags & 0x400 ) {
					pTurretInfo->pitchCap -= 0.1f;
					if ( pTurretInfo->pitchCap <= pTurretInfo->arcmin[0] ) {
						pTurretInfo->flags &= ~0x200;
					}
				} else {
					pTurretInfo->pitchCap += 0.1f;
					if ( pTurretInfo->pitchCap >= pTurretInfo->arcmax[0] ) {
						pTurretInfo->flags &= ~0x200;
					}
				}
			}
		} else {
			pTurretInfo->flags &= ~0x200;
		}

		// blend between the pitch below and the pitch above the gunner's height
		fHeightFrac = ( fHeight - fPrevHeight ) / ( vTrans[2] - fPrevHeight );
		TURRET_SET_ANIM_WEIGHT( childAnim, fHeightFrac );
		prevChildAnim = trap_XAnimGetChildAt( turretAnim, i - 1 );
		TURRET_SET_ANIM_WEIGHT( prevChildAnim, 1.0f - fHeightFrac );
		prevYawAnim = trap_XAnimGetChildAt( prevChildAnim, prevIndex );
		TURRET_SET_ANIM_WEIGHT( prevYawAnim, 1.0f - fPrevFrac );
		if ( fPrevFrac != 0 ) {
			prevYawAnim = trap_XAnimGetChildAt( prevChildAnim, prevIndex + 1 );
			TURRET_SET_ANIM_WEIGHT( prevYawAnim, fPrevFrac );
		}
	} else {
		tagAim = G_DObjGetLocalTagMatrix( pTurret, "tag_aim" );
		if ( !tagAim ) {
			Com_Printf( "WARNING: aborting turret behavior since 'tag_aim' does not exist\n" );
			Actor_StopUseTurret( self );
			Actor_SetState( self, self->sentient->pEnemy ? AIS_EXPOSED : AIS_NONCOMBAT );
			return 1;
		}

		// out of the anims' range: cap the turret pitch at the angle the gunner
		// can still reach
		if ( ( pTurretInfo->flags & 0x20 ) && !TURRET_ORIGIN_ERROR( pTurretInfo )[0]
			 && !TURRET_ORIGIN_ERROR( pTurretInfo )[1] && !TURRET_ORIGIN_ERROR( pTurretInfo )[2] ) {
			vDelta[0] = VectorDistance2D( tagMat + 12, tagAim + 12 );
			vDelta[1] = tagMat[14] - tagAim[14];
			vDesired[0] = vDelta[0];
			vDesired[1] = ent->tagInfo->axis[3][2] - vTrans[2] - tagAim[14];
			VectorNormalize2D( vDelta );
			VectorNormalize2D( vDesired );
			fDot = vDelta[0] * vDesired[0] + vDelta[1] * vDesired[1];
			if ( fDot < 0 ) {
				fAngle = 90.0f;
			} else if ( fDot > 1.0f ) {
				fAngle = 0;
			} else {
				fAngle = (float)( (float)acos( fDot ) * 180.0f ) / M_PI;
			}
			if ( !i ) {
				pTurretInfo->pitchCap = pTurret->s.angles2[0] - fAngle;
				pTurretInfo->flags = ( pTurretInfo->flags & ~0x400 ) | 0x200;
			} else {
				pTurretInfo->pitchCap = pTurret->s.angles2[0] + fAngle;
				pTurretInfo->flags |= 0x600;
			}
		} else {
			pTurretInfo->flags &= ~0x200;
		}

		self->pszDebugInfo = ( pTurretInfo->flags & 2 ) ? "auto_turret EXCEEDED ANIM RANGE" : "manual_turret EXCEEDED ANIM RANGE";
		TURRET_SET_ANIM_WEIGHT( childAnim, 1.0f );
	}

	// put the gunner where the blended anims say, relative to the turret
	trap_XAnimCalcAbsDelta( tree, turretAnim, vRot, vTrans );
	VectorAngleMultiply( vTrans, fYaw );
	axis[3][0] = vTrans[0] + tagMat[12];
	axis[3][1] = vTrans[1] + tagMat[13];
	axis[3][2] = ent->tagInfo->axis[3][2];
	YawToAxis( RotationToYaw( vRot ) + fYaw, axis );
	AnglesToAxis( pTurret->r.currentAngles, turretAxis );
	VectorCopy( pTurret->r.currentOrigin, turretAxis[3] );
	MatrixMultiply43( axis, turretAxis, worldAxis );
	AxisToAngles( worldAxis, angles );
	VectorCopy( worldAxis[3], origin );

	if ( !( pTurretInfo->flags & 0x20 ) ) {
		pTurretInfo->flags |= 0x20;
		VectorSubtract( ent->r.currentOrigin, origin, TURRET_ORIGIN_ERROR( pTurretInfo ) );
		AnglesSubtract( ent->r.currentAngles, angles, TURRET_ANGLES_ERROR( pTurretInfo ) );
	}
	G_ReduceOriginError( origin, TURRET_ORIGIN_ERROR( pTurretInfo ), 0.05f );
	G_ReduceAnglesError( angles, TURRET_ANGLES_ERROR( pTurretInfo ), 0.05f, 540.0f );

	VectorCopy( angles, ent->r.currentAngles );
	Actor_SetDesiredAngles( &self->CodeOrient, angles[0], angles[1] );
	Actor_SetLookAngles( self, ent->r.currentAngles[0], ent->r.currentAngles[1] );

	if ( !pTurret->tagInfo ) {
		self->Physics.ePhysicsType = 1;
		self->Physics.vWishDelta[0] = origin[0] - ent->r.currentOrigin[0];
		self->Physics.vWishDelta[1] = origin[1] - ent->r.currentOrigin[1];
		self->Physics.vWishDelta[2] = 0;
		Actor_DoMove( self );
		G_TouchEnts( ent, self->Physics.iNumTouch, self->Physics.iTouchEnts );
		G_CalcTagAxis( ent, qfalse );

		// blocked while the turret is settled inside its arcs: narrow the arc
		// on that side, or give up the turret
		if ( self->Physics.iHitEntnum != ENTITYNUM_NONE && level.time - self->iStateTime >= 1000
			 && pTurret->s.angles2[0] <= pTurretInfo->arcmax[0] && pTurret->s.angles2[0] >= pTurretInfo->arcmin[0]
			 && pTurret->s.angles2[1] <= pTurretInfo->arcmax[1] && pTurret->s.angles2[1] >= pTurretInfo->arcmin[1]
			 && !TURRET_ORIGIN_ERROR( pTurretInfo )[0] && !TURRET_ORIGIN_ERROR( pTurretInfo )[1]
			 && !TURRET_ORIGIN_ERROR( pTurretInfo )[2] && !TURRET_ANGLES_ERROR( pTurretInfo )[0]
			 && !TURRET_ANGLES_ERROR( pTurretInfo )[1] && !TURRET_ANGLES_ERROR( pTurretInfo )[2] ) {
			pHit = &level.gentities[self->Physics.iHitEntnum];
			if ( !pHit->sentient ) {
				if ( pTurret->s.angles2[1] >= 0 ) {
					pTurretInfo->arcmax[1] -= 1.0f;
					if ( pTurretInfo->arcmax[1] >= 0 ) {
						Com_Printf( "WARNING: capping leftarc of turret at (%.2f, %.2f, %.2f) to %.2f\n",
									pTurret->r.currentOrigin[0], pTurret->r.currentOrigin[1],
									pTurret->r.currentOrigin[2], pTurretInfo->arcmax[1] );
						goto done;
					}
					pTurretInfo->arcmax[1] = 0;
				} else {
					pTurretInfo->arcmin[1] += 1.0f;
					if ( pTurretInfo->arcmin[1] <= 0 ) {
						Com_Printf( "WARNING: capping rightarc of turret at (%.2f, %.2f, %.2f) to %.2f\n",
									pTurret->r.currentOrigin[0], pTurret->r.currentOrigin[1],
									pTurret->r.currentOrigin[2], -pTurretInfo->arcmin[1] );
						goto done;
					}
					pTurretInfo->arcmin[1] = 0;
				}
				Com_Printf( "WARNING: AI %d at (%.2f, %.2f, %.2f) with turret angles (%.2f, %.2f) detaching from turret due to obstruction\n",
							self->ent->s.number, self->ent->r.currentOrigin[0], self->ent->r.currentOrigin[1],
							self->ent->r.currentOrigin[2], pTurret->s.angles2[0], pTurret->s.angles2[1] );
			}

			Actor_StopUseTurret( self );
			if ( pHit->client && ( ( 1 << pHit->sentient->eTeam )
								   & ~( 1 << Sentient_EnemyTeam( self->ent->sentient->eTeam ) ) ) ) {
				Scr_AddEntity( pHit );
				Scr_Notify( self->ent, scr_const.trigger, 1 );
			}
			Actor_SetState( self, self->sentient->pEnemy ? AIS_EXPOSED : AIS_NONCOMBAT );
			return 1;
		}
	} else {
		VectorCopy( origin, ent->r.currentOrigin );
		G_CalcTagAxis( ent, qtrue );
	}

done:
	VectorClear( self->Physics.vVelocity );
	VectorClear( self->Physics.vWishDelta );
	G_DoTouchTriggers( self->ent, self->ent->r.currentOrigin );
	G_TouchVehicles( self->ent, self->ent->r.currentOrigin );
	return 0;
}

/*
=================
Actor_Turret_Think
=================
*/
int __fastcall Actor_Turret_Think( actor_t *self ) {
	gentity_t *pTurret;
	turretInfo_t *pTurretInfo;
	scr_animscript_t *pAnimScriptFunc;

	if ( !Actor_IsUsingTurret( self ) ) {
		Actor_StopUseTurret( self );
		Actor_SetState( self, self->sentient->pEnemy ? AIS_EXPOSED : AIS_NONCOMBAT );
		return 1;
	}

	pTurret = self->pTurret;
	pTurretInfo = pTurret->pTurretInfo;
	if ( !G_EntIsLinkedTo( self->ent, pTurret ) || ( pTurretInfo->flags & 0x80 ) ) {
		Actor_DetachTurret( self );
		self->pTurret = NULL;
		Actor_SetState( self, self->sentient->pEnemy ? AIS_EXPOSED : AIS_NONCOMBAT );
		return 1;
	}

	if ( self->pGrenade && !pTurret->tagInfo ) {
		if ( !Actor_Grenade_IsPointSafe( self, self->ent->r.currentOrigin ) ) {
			Actor_StopUseTurret( self );
			Actor_SetState( self, AIS_GRENADE );
			return 1;
		}
		self->pGrenade = NULL;
	}

	if ( self->pFavoriteEnemy ) {
		Actor_UpdateLastKnownPos( self, self->pFavoriteEnemy );
	}
	Actor_UpdateSight( self );
	Actor_UpdateThreat( self, qfalse );

	switch ( pTurretInfo->state ) {
	case 0:
		self->pszDebugInfo = ( pTurretInfo->flags & 2 ) ? "auto_turret_idle" : "manual_turret_idle";
		break;
	case 1:
		self->pszDebugInfo = ( pTurretInfo->flags & 2 ) ? "auto_turret_firing_head" : "manual_turret_firing_head";
		break;
	case 2:
		self->pszDebugInfo = ( pTurretInfo->flags & 2 ) ? "auto_turret_firing_feet" : "manual_turret_firing_feet";
		break;
	}

	pAnimScriptFunc = &g_scr_data.weaponScripts[self->pTurret->s.weapon];
	if ( !pAnimScriptFunc->func ) {
		Com_Error( ERR_DROP, "\x15no script specified for weapon info '%s' being used by AI",
				   bg_weaponInfo[self->pTurret->s.weapon]->szInternalName );
	}
	Actor_AnimSpecific( self, pAnimScriptFunc, AI_ANIM_USE_BOTH_DELTAS_ZONLY_PHYSICS, false );
	return Actor_Turret_PostThink( self );
}

/*
=================
Actor_Turret_Touch
=================
*/
void __fastcall Actor_Turret_Touch( actor_t *self, gentity_t *pOther ) {
	if ( pOther->sentient ) {
		Actor_UpdateLastKnownPos( self, pOther->sentient );
	}
}

/*
=================
Actor_Turret_Pain

Shot by an enemy: turn the turret on him, or get off it the second time
=================
*/
void __fastcall Actor_Turret_Pain( actor_t *self, gentity_t *pAttacker, int iDamage, const float *vPoint,
								   int iMod, const float *vDir, int hitLoc ) {
	turretInfo_t *pTurretInfo;

	if ( !pAttacker->sentient || !Actor_IsUsingTurret( self ) ) {
		return;
	}
	if ( pAttacker->sentient->eTeam != Sentient_EnemyTeam( self->sentient->eTeam ) ) {
		return;
	}

	pTurretInfo = self->pTurret->pTurretInfo;
	if ( pTurretInfo->flags & 0x10 ) {
		Actor_StopUseTurret( self );
	} else {
		pTurretInfo->flags |= 0x10;
		pTurretInfo->targetSentient = pAttacker->sentient;
	}
}

/*
=================
Actor_IsUsingTurret
=================
*/
qboolean Actor_IsUsingTurret( actor_t *self ) {
	return self->pTurret && &g_entities[self->pTurret->r.ownerNum] == self->ent;
}

/*
=================
Actor_UseTurret
=================
*/
qboolean Actor_UseTurret( actor_t *self, gentity_t *pTurret ) {
	if ( !turret_canuse( self, pTurret ) ) {
		self->pTurret = NULL;
		return qfalse;
	}
	self->pTurret = pTurret;
	return qtrue;
}

/*
=================
Actor_StopUseTurret
=================
*/
void Actor_StopUseTurret( actor_t *self ) {
	if ( Actor_IsUsingTurret( self ) ) {
		Actor_DetachTurret( self );
	}
	self->pTurret = NULL;
}
