// actor_lookat.cpp -- turning an actor's head towards a point with the
// look-at blend anims

#include "g_local.h"

/*
=================
Actor_InitLookAt
=================
*/
void Actor_InitLookAt( actor_t *self ) {
	self->bDoLookAt = qfalse;
	VectorClear( self->vLookAtPos );
	self->fLookAtTurnAngle = 0;
	self->fLookAtTurnSpeed = 0;
	self->fLookAtTurnAccel = 120.0f;
	self->fLookAtAnimYawLimit = 90.0f;
	self->fLookAtYawLimit = 90.0f;
	self->bLookAtSetup = qfalse;
}

/*
=================
Actor_SetLookAtAnimNodes
=================
*/
void Actor_SetLookAtAnimNodes( actor_t *self, scr_anim_t animStraight, scr_anim_t animLeft,
							   scr_anim_t animRight ) {
	XAnimTree *tree;

	tree = G_GetActorAnimTree( self );

	self->animLookAtStraight = animStraight;
	self->animLookAtLeft = animLeft;
	self->animLookAtRight = animRight;

	trap_XAnimClearTreeGoalWeights( tree, animLeft, 0 );
	trap_XAnimClearTreeGoalWeights( tree, self->animLookAtRight, 0 );
	trap_XAnimSetCompleteGoalWeight( tree, self->animLookAtStraight, 1.0f, 0, 1.0f, 0, 0 );

	self->fLookAtAnimBlendRate = 0;
	self->fLookAtLimitBlendRate = 0;
	self->iLookAtBlendEndTime = level.time;
	self->bLookAtSetup = qtrue;
}

/*
=================
Actor_SetLookAt
=================
*/
void Actor_SetLookAt( actor_t *self, const vec3_t vPosition, float fTurnAccel ) {
	VectorCopy( vPosition, self->vLookAtPos );
	if ( fTurnAccel > 20.0f ) {
		self->fLookAtTurnAccel = fTurnAccel;
	}
	self->bDoLookAt = qtrue;
	if ( self->fLookAtTurnAccel < 20.0f ) {
		self->fLookAtTurnAccel = 20.0f;
	}
}

/*
=================
Actor_CurrentLookAtAnimYawMax

The anim yaw limit, still blending towards its last setting
=================
*/
static float Actor_CurrentLookAtAnimYawMax( actor_t *self ) {
	int iTimeLeft;
	float fYawMax;

	iTimeLeft = self->iLookAtBlendEndTime - level.time;
	if ( iTimeLeft < 0 ) {
		iTimeLeft = 0;
	}

	fYawMax = self->fLookAtAnimYawLimit - iTimeLeft * self->fLookAtAnimBlendRate;
	if ( fYawMax < 0 ) {
		return 0;
	}
	if ( fYawMax > 180.0f ) {
		return 180.0f;
	}
	return fYawMax;
}

/*
=================
Actor_CurrentLookAtYawMax
=================
*/
static float Actor_CurrentLookAtYawMax( actor_t *self ) {
	int iTimeLeft;
	float fYawMax;

	iTimeLeft = self->iLookAtBlendEndTime - level.time;
	if ( iTimeLeft < 0 ) {
		iTimeLeft = 0;
	}

	fYawMax = self->fLookAtYawLimit - iTimeLeft * self->fLookAtLimitBlendRate;
	if ( fYawMax < 0 ) {
		return 0;
	}
	if ( fYawMax > 180.0f ) {
		return 180.0f;
	}
	return fYawMax;
}

/*
=================
Actor_SetLookAtYawLimits

Blends the yaw limits to the new values over fBlendTime seconds
=================
*/
void Actor_SetLookAtYawLimits( actor_t *self, float fAnimYawLimit, float fYawLimit,
							   float fBlendTime ) {
	float fAnimDelta;
	float fDelta;
	float fScale;

	if ( fAnimYawLimit == self->fLookAtAnimYawLimit && fYawLimit == self->fLookAtYawLimit ) {
		return;
	}

	fAnimDelta = fAnimYawLimit - Actor_CurrentLookAtAnimYawMax( self );
	self->fLookAtAnimYawLimit = fAnimYawLimit;
	fDelta = fYawLimit - Actor_CurrentLookAtYawMax( self );
	self->fLookAtYawLimit = fYawLimit;

	self->iLookAtBlendEndTime = level.time - (int)( fBlendTime * -1000.0f );
	if ( fBlendTime == 0 ) {
		self->fLookAtAnimBlendRate = 9999.0f;
		self->fLookAtLimitBlendRate = 9999.0f;
	} else {
		fScale = 0.001f / fBlendTime;
		self->fLookAtAnimBlendRate = fAnimDelta * fScale;
		self->fLookAtLimitBlendRate = fDelta * fScale;
	}
}

/*
=================
Actor_StopLookAt
=================
*/
void Actor_StopLookAt( actor_t *self, float fTurnAccel ) {
	if ( fTurnAccel > 20.0f ) {
		self->fLookAtTurnAccel = fTurnAccel;
	}
	self->bDoLookAt = qfalse;
}

/*
=================
Actor_UpdateLookAt

Turns the head towards the look-at point, accelerating and braking, and
blends the straight / left / right anims by the head's yaw
=================
*/
void Actor_UpdateLookAt( actor_t *self ) {
	qboolean bFlip;
	float fYawMax;
	float fDesiredAngle;
	float fDelta;
	float fSpeed;
	float fMaxSpeed;
	float fBodyYaw;
	float fBlend;
	float fWeight;
	vec3_t vDelta;
	vec3_t vAngles;
	XAnimTree *tree;

	bFlip = qfalse;
	if ( !self->bLookAtSetup ) {
		return;
	}
	if ( !( self->bDoLookAt && self->fLookAtAnimYawLimit != 0 && self->fLookAtYawLimit != 0 )
		 && self->fLookAtTurnAngle == 0 ) {
		return;
	}

	fYawMax = Actor_CurrentLookAtYawMax( self );
	Sentient_GetEyePosition( self->sentient, vAngles );
	VectorSubtract( self->vLookAtPos, vAngles, vDelta );
	vectoangles( vDelta, vAngles );

	if ( self->bDoLookAt && self->fLookAtAnimYawLimit != 0 && self->fLookAtYawLimit != 0 ) {
		fBodyYaw = self->ent->r.currentAngles[YAW];
		fDesiredAngle = AngleSubtract( fBodyYaw, vAngles[YAW] );
		if ( fDesiredAngle < -fYawMax ) {
			fDesiredAngle = -fYawMax;
		} else if ( fDesiredAngle > fYawMax ) {
			fDesiredAngle = fYawMax;
		}
	} else {
		fDesiredAngle = 0;
	}

	fDelta = fDesiredAngle - self->fLookAtTurnAngle;
	if ( fabs( fDelta ) < 1.0 ) {
		self->fLookAtTurnAngle = fDesiredAngle;
		self->fLookAtTurnSpeed = 0;
	} else {
		fSpeed = self->fLookAtTurnSpeed;

		// work on a positive turn
		if ( fDesiredAngle < 0 || ( fDesiredAngle == 0 && fDelta < 0 ) ) {
			bFlip = qtrue;
			fSpeed *= -1.0f;
			fDesiredAngle *= -1.0f;
			fDelta *= -1.0f;
		}

		if ( fDelta < 0 ) {
			if ( -0.1f * fSpeed <= fDelta ) {
				fSpeed *= 1.5f;
				if ( fSpeed > -10.0f ) {
					fSpeed = -10.0f;
				} else if ( -0.1f * fSpeed > fDelta ) {
					fSpeed = fDelta * -10.0f - 0.1f;
				}
			} else {
				fSpeed -= self->fLookAtTurnAccel * 0.05f;
			}
		} else {
			if ( 0.1f * fSpeed >= fDelta ) {
				fSpeed -= 0.5f * fSpeed;
				if ( fSpeed < 10.0f ) {
					fSpeed = 10.0f;
				} else if ( 0.1f * fSpeed < fDelta ) {
					fSpeed = fDelta * 10.0f + 0.1f;
				}
			} else {
				fSpeed += self->fLookAtTurnAccel * 0.05f;
			}
		}

		fMaxSpeed = self->fLookAtTurnAccel * 0.22f;
		if ( fSpeed > fMaxSpeed ) {
			fSpeed = fMaxSpeed;
		}

		if ( bFlip ) {
			fSpeed *= -1.0f;
			fDesiredAngle *= -1.0f;
		}

		self->fLookAtTurnSpeed = fSpeed;
		if ( self->fLookAtTurnAngle < fDesiredAngle ) {
			self->fLookAtTurnAngle += fSpeed * 0.05f;
			if ( self->fLookAtTurnAngle >= fDesiredAngle ) {
				self->fLookAtTurnAngle = fDesiredAngle;
				self->fLookAtTurnSpeed = 0;
			}
		} else {
			self->fLookAtTurnAngle += fSpeed * 0.05f;
			if ( self->fLookAtTurnAngle <= fDesiredAngle ) {
				self->fLookAtTurnAngle = fDesiredAngle;
				self->fLookAtTurnSpeed = 0;
			}
		}
	}

	tree = G_GetEntAnimTree( self->ent );
	fBlend = self->fLookAtTurnAngle / Actor_CurrentLookAtAnimYawMax( self ) * 0.5f;
	if ( fBlend > 1.0f ) {
		fBlend = 1.0f;
	} else if ( fBlend < -1.0f ) {
		fBlend = -1.0f;
	}

	if ( fBlend > 0 ) {
		fWeight = trap_XAnimGetWeight( tree, self->animLookAtRight );
		if ( fBlend != fWeight ) {
			trap_XAnimSetCompleteGoalWeight( tree, self->animLookAtRight, fBlend,
											 0.075f / (float)fabs( fBlend - fWeight ), 1.0f, 0, 0 );
		}
		fWeight = trap_XAnimGetWeight( tree, self->animLookAtLeft );
		if ( fWeight != 0 ) {
			trap_XAnimSetCompleteGoalWeight( tree, self->animLookAtLeft, 0, 0.075f / fWeight, 1.0f, 0, 0 );
		}
	} else {
		fBlend *= -1.0f;
		fWeight = trap_XAnimGetWeight( tree, self->animLookAtLeft );
		if ( fBlend != fWeight ) {
			trap_XAnimSetCompleteGoalWeight( tree, self->animLookAtLeft, fBlend,
											 0.075f / (float)fabs( fBlend - fWeight ), 1.0f, 0, 0 );
		}
		fWeight = trap_XAnimGetWeight( tree, self->animLookAtRight );
		if ( fWeight != 0 ) {
			trap_XAnimSetCompleteGoalWeight( tree, self->animLookAtRight, 0, 0.075f / fWeight, 1.0f, 0, 0 );
		}
	}

	fBlend = 1.0f - fBlend;
	fWeight = trap_XAnimGetWeight( tree, self->animLookAtStraight );
	if ( fBlend != fWeight ) {
		trap_XAnimSetCompleteGoalWeight( tree, self->animLookAtStraight, fBlend,
										 0.075f / (float)fabs( fBlend - fWeight ), 1.0f, 0, 0 );
	}
}
