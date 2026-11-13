//===========================================================================
// bg_animation.c
//
//	Incorporates several elements related to the new flexible animation system.
//
//	This includes scripting elements, support routines for new animation set
//	reference system and other bits and pieces.
//
//===========================================================================

#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <stdio.h>
#include <stdarg.h>
#include <math.h>

#include "bg_public.h"
#ifdef CGAMEDLL
#include "../cgame_mp/cg_local.h"
#else
#include "g_local.h"
#endif

void Com_BeginParseSession( const char *name );
void Com_EndParseSession( void );
char *Com_Parse( char **data_p );
char *Com_ParseOnLine( char **data_p );
void Com_UngetToken( void );
void Com_BitSet( int array[], int bitNum );
int Com_GetCurrentParseLine( void );
int Q_strncmp( const char *s1, const char *s2, int n );
void Q_strcat( char *dest, int size, const char *src );
float AngleMod( float a );
float AngleNormalize360( float angle );
float AngleSubtract( float a1, float a2 );
float AngleNormalize180( float angle );
#ifndef CGAMEDLL
vec_t VectorDistance( const vec3_t p1, const vec3_t p2 );
#endif

#define BG_ANIM_HANDLE(anim) (anim)
#define BG_ANIM_KNOB_HANDLE(anim) (anim)

// the game looks up the DObj of an entity, cgame is handed the DObj
#ifdef CGAMEDLL

#define BG_DOBJ_PARM                struct DObj_s *obj
#define BG_DObjSetLocalTag          CG_DObjSetLocalTag
#define BG_DObjSetControlTagAngles  CG_DObjSetControlTagAngles
#define BG_DOBJ                     obj

#else

#define BG_DOBJ_PARM                gentity_t *ent
#define BG_DObjSetLocalTag          G_DObjSetLocalTag
#define BG_DObjSetControlTagAngles  G_DObjSetControlTagAngles
#define BG_DOBJ                     ent

#endif

// set by Scr_FarHook
extern int ( *Scr_GetAnimsIndex )( XAnim *anims );
extern void ( *Scr_FindAnim )( const char *treeName, const char *animName, scr_anim_t *anim );
extern void *( *Scr_FindAnimTree )( const char *treeName );

// animation clock
bgGameClock_t bg;

// cgame has the cvar under its own prefix
#ifdef CGAMEDLL
#define bg_debugAnim    cg_debuganim
#endif
extern vmCvar_t bg_debugAnim;
extern vmCvar_t bg_swingSpeed;

// for the cg_debugProneCheck 4/5/6 debug poses
#ifdef CGAMEDLL
#define BG_DEBUG_PRONE_SIN()  ( (float)sin( bg.time * 0.003f + debugClientNum ) )
#endif

// all the animation state
bgs_t bgs;

// the movetypes of a player on a ladder
#define ANIM_MT_CLIMBING_MASK       ( ( 1 << ANIM_MT_CLIMBUP ) | ( 1 << ANIM_MT_CLIMBDOWN ) )

void BG_UpdateConditionValue( int client, int condition, int value, qboolean checkConversion );

#define MAX_ANIM_DEFINES 16

// this is used globally within this file to reduce redundant params
static animScriptData_t *globalScriptData;
static loadAnim_t *globalAnims;
static int *globalNumAnims;

static char *globalFilename = "mp/playeranim.script";   // to prevent redundant params
static qboolean animScriptLoaded;
static char globalScriptText[100000];

// these are used globally during script parsing
static int numDefines[NUM_ANIM_CONDITIONS];
static char defineStrings[10000];                                       // stores the actual strings
static int defineStringsOffset;
static animStringItem_t defineStr[NUM_ANIM_CONDITIONS][MAX_ANIM_DEFINES];
static int defineBits[NUM_ANIM_CONDITIONS][MAX_ANIM_DEFINES][2];

static scriptAnimMoveTypes_t parseMovetype;
static int parseEvent;

static animStringItem_t weaponStrings[MAX_WEAPONS];


static animStringItem_t animStateStr[] = {
	{"RELAXED", -1},
	{"QUERY", -1},
	{"ALERT", -1},
	{"COMBAT", -1},

	{NULL, -1},
};

static animStringItem_t animMoveTypesStr[] = {
	{"** UNUSED **", -1},
	{"IDLE", -1},
	{"IDLECR", -1},
	{"IDLEPRONE", -1},
	{"WALK", -1},
	{"WALKBK", -1},
	{"WALKCR", -1},
	{"WALKCRBK", -1},
	{"WALKPRONE", -1},
	{"WALKPRONEBK", -1},
	{"RUN", -1},
	{"RUNBK", -1},
	{"RUNCR", -1},
	{"RUNCRBK", -1},
	{"TURNRIGHT", -1},
	{"TURNLEFT", -1},
	{"CLIMBUP", -1},
	{"CLIMBDOWN", -1},

	{NULL, -1},
};

static animStringItem_t animEventTypesStr[] = {
	{"PAIN", -1},
	{"DEATH", -1},
	{"FIREWEAPON", -1},
	{"JUMP", -1},
	{"JUMPBK", -1},
	{"LAND", -1},
	{"DROPWEAPON", -1},
	{"RAISEWEAPON", -1},
	{"CLIMBMOUNT", -1},
	{"CLIMBDISMOUNT", -1},
	{"RELOAD", -1},
	{"CROUCH_TO_PRONE", -1},
	{"PRONE_TO_CROUCH", -1},
	{"MELEEATTACK", -1},

	{NULL, -1},
};

static animStringItem_t animBodyPartsStr[] = {
	{"** UNUSED **", -1},
	{"LEGS", -1},
	{"TORSO", -1},
	{"BOTH", -1},

	{NULL, -1},
};

//------------------------------------------------------------
// conditions

animStringItem_t animConditionPositionsStr[] = {
	{"** UNUSED **", -1},
	{"BEHIND", -1},
	{"INFRONT", -1},
	{"RIGHT", -1},
	{"LEFT", -1},

	{NULL, -1},
};

static animStringItem_t animConditionMountedStr[] = {
	{"** UNUSED **", -1},
	{"MG42", -1},

	{NULL, -1},
};

// the weapon classes, as the animation script spells them
static animStringItem_t animWeaponClassStr[] = {
	{"RIFLE", -1},
	{"MG", -1},
	{"SMG", -1},
	{"PISTOL", -1},
	{"GRENADE", -1},
	{"ROCKETLAUNCHER", -1},
	{"TURRET", -1},
	{"NON-PLAYER", -1},

	{NULL, -1},
};

static animStringItem_t animWeaponPositionStr[] = {
	{"HIP", -1},
	{"ADS", -1},

	{NULL, -1},
};

static animStringItem_t animStrafeStateStr[] = {
	{"NOT", -1},
	{"LEFT", -1},
	{"RIGHT", -1},

	{NULL, -1},
};

typedef struct animConditionTable_t {
	animScriptConditionTypes_t type;
	animStringItem_t            *values;
} animConditionTable_t;

static animStringItem_t animConditionsStr[] = {
	{"WEAPONS", -1},
	{"WEAPONCLASS", -1},
	{"MOUNTED", -1},
	{"MOVETYPE", -1},
	{"UNDERHAND", -1},
	{"CROUCHING", -1},
	{"FIRING", -1},
	{"WEAPON_POSITION", -1},
	{"STRAFING", -1},

	{NULL, -1},
};

static animConditionTable_t animConditionsTable[NUM_ANIM_CONDITIONS] = {
	{ANIM_CONDTYPE_BITFLAGS,        weaponStrings},
	{ANIM_CONDTYPE_BITFLAGS,        animWeaponClassStr},
	{ANIM_CONDTYPE_VALUE,           animConditionMountedStr},
	{ANIM_CONDTYPE_BITFLAGS,        animMoveTypesStr},
	{ANIM_CONDTYPE_VALUE,           NULL},
	{ANIM_CONDTYPE_VALUE,           NULL},
	{ANIM_CONDTYPE_VALUE,           NULL},
	{ANIM_CONDTYPE_VALUE,           animWeaponPositionStr},
	{ANIM_CONDTYPE_VALUE,           animStrafeStateStr},
};

static const char *controller_names[6] = {
	"back_low",
	"back_mid",
	"back_up",
	"neck",
	"head",
	"pelvis"
};

//------------------------------------------------------------

/*
================
BG_StringHashValue

  return a hash value for the given string
================
*/
static int BG_StringHashValue( const char *fname ) {
	int i;
	int hash;
	char letter;

	hash = 0;
	i = 0;
	while ( fname[i] != '\0' ) {
		letter = tolower( fname[i] );
		hash += letter * ( i + 119 );
		i++;
	}
	if ( hash == -1 ) {
		hash = 0;   // never return -1
	}
	return hash;
}

/*
=================
BG_AnimParseError
=================
*/
void QDECL BG_AnimParseError( const char *msg, ... ) {
	va_list argptr;
	char text[1024];

	va_start( argptr, msg );
	vsprintf( text, msg, argptr );
	va_end( argptr );

	if ( globalFilename ) {
		Com_Error( ERR_DROP, "\x15" "%s: (%s, line %i)", text, globalFilename, Com_GetCurrentParseLine() + 1 );
	} else {
		Com_Error( ERR_DROP, "\x15" "%s", text );
	}
}

/*
=================
BG_AnimationIndexForString

  while the animation list is being built a new name is added to it, after that
  the name has to be in the animation table
=================
*/
int BG_AnimationIndexForString( char *string ) {
	int i, hash, num;
	animation_t *anim;
	loadAnim_t *newAnim;

	if ( !globalAnims ) {
		hash = BG_StringHashValue( string );
		for ( i = 0, anim = globalScriptData->animations; i < globalScriptData->numAnimations; i++, anim++ ) {
			if ( hash == anim->nameHash && !Q_stricmp( string, anim->name ) ) {
				return i;
			}
		}

		BG_AnimParseError( "BG_AnimationIndexForString: unknown player animation '%s'", string );
		return -1;      // shutup compiler
	}

	hash = BG_StringHashValue( string );
	num = *globalNumAnims;
	for ( i = 0; i < num; i++ ) {
		if ( hash == globalAnims[i].iNameHash && !Q_stricmp( string, globalAnims[i].szAnimName ) ) {
			return i;
		}
	}
	newAnim = &globalAnims[num];
	Scr_FindAnim( "multiplayer", string, &newAnim->anim );
	strcpy( newAnim->szAnimName, string );
	newAnim->iNameHash = hash;
	( *globalNumAnims )++;
	return *globalNumAnims - 1;
}

/*
=================
BG_AnimationForString
=================
*/
animation_t *BG_AnimationForString( char *string ) {
	int i, hash;
	animation_t *anim;

	hash = BG_StringHashValue( string );

	for ( i = 0, anim = globalScriptData->animations; i < globalScriptData->numAnimations; i++, anim++ ) {
		if ( hash == anim->nameHash && !Q_stricmp( string, anim->name ) ) {
			return anim;
		}
	}

	Com_Error( ERR_DROP, "\x15" "BG_AnimationForString: unknown player animation '%s'", string );
	return NULL;    // shutup compiler
}

/*
=================
BG_IndexForString

  errors out if no match found
=================
*/
int BG_IndexForString( char *token, animStringItem_t *strings, qboolean allowFail ) {
	int i, hash;
	animStringItem_t *strav;

	hash = BG_StringHashValue( token );

	for ( i = 0, strav = strings; strav->string; strav++, i++ ) {
		if ( strav->hash == -1 ) {
			strav->hash = BG_StringHashValue( strav->string );
		}
		if ( hash == strav->hash && !Q_stricmp( token, strav->string ) ) {
			return i;
		}
	}

	if ( !allowFail ) {
		BG_AnimParseError( "BG_IndexForString: unknown token '%s'", token );
	}

	return -1;
}

/*
===============
BG_CopyStringIntoBuffer
===============
*/
char *BG_CopyStringIntoBuffer( const char *string, char *buffer, unsigned int bufSize, int *offset ) {
	char *pch;

	// check for overloaded buffer
	if ( *offset + strlen( string ) + 1 >= bufSize ) {
		BG_AnimParseError( "BG_CopyStringIntoBuffer: out of buffer space" );
	}

	pch = &buffer[*offset];

	// safe to do a strcpy since we've already checked for overrun
	strcpy( pch, string );

	// move the offset along
	*offset += strlen( string ) + 1;

	return pch;
}

/*
============
BG_InitWeaponStrings

  Builds the list of weapon names from the parsed weapon files.  Slot 0 is the
  "none" entry the script uses for an unarmed player.
============
*/
void BG_InitWeaponStrings( void ) {
	int i;

	memset( weaponStrings, 0, sizeof( weaponStrings ) );

	weaponStrings[0].string = "none";
	weaponStrings[0].hash = BG_StringHashValue( weaponStrings[0].string );

	for ( i = 1; i <= BG_GetNumWeapons(); i++ ) {
		weaponStrings[i].string = BG_GetInfoForWeapon( i )->szInternalName;
		weaponStrings[i].hash = BG_StringHashValue( weaponStrings[i].string );
	}
}

/*
=================
BG_LoadAnimForAnimIndex

  Finds the animation list entry with this animation index.
=================
*/
loadAnim_t *BG_LoadAnimForAnimIndex( unsigned int animIndex ) {
	int i;
	loadAnim_t *anim;

	if ( animIndex >= globalScriptData->numAnimations ) {
		Com_Error( ERR_DROP, "\x15" "Player animation index %i out of 0 to %i range",
				   animIndex, globalScriptData->numAnimations );
	}

	for ( i = 0, anim = globalAnims; i < *globalNumAnims; i++, anim++ ) {
		if ( animIndex == anim->anim.index ) {
			return anim;
		}
	}

	return NULL;
}

/*
=================
BG_SetupAnimNoteTypes

  Marks every animation the RELOAD event script plays, through
  animation_t.noteType.
=================
*/
void BG_SetupAnimNoteTypes( animScriptData_t *scriptData ) {
	int i, j;
	animScript_t *script;
	animScriptItem_t *item;
	animScriptCommand_t *command;

	for ( i = 0; i < scriptData->numAnimations; i++ ) {
		scriptData->animations[i].noteType = 0;
	}

	script = &scriptData->scriptEvents[ANIM_ET_RELOAD];
	for ( i = 0; i < script->numItems; i++ ) {
		item = script->items[i];
		for ( j = 0; j < item->numCommands; j++ ) {
			command = &item->commands[j];
			if ( command->bodyPart[0] ) {
				scriptData->animations[command->animIndex[0]].noteType = 1;
			}
			if ( command->bodyPart[1] ) {
				scriptData->animations[command->animIndex[1]].noteType = 1;
			}
		}
	}
}

/*
=================
BG_FinalizePlayerAnims

  Builds the animation table out of the script anim tree, then parses the
  script itself on top of it.
=================
*/
void BG_FinalizePlayerAnims( void ) {
	animScriptData_t *scriptData;
	loadAnim_t *listAnim;
	animation_t *anim;
	scr_anim_t treeAnim;
	XAnim *tree;
	int numAnims;
	int i;
	int len;
	float deltaRot[2];
	vec3_t deltaPos;

	scriptData = globalScriptData;
	tree = scriptData->animTree;
	treeAnim.tree = (unsigned short)Scr_GetAnimsIndex( tree );

	numAnims = trap_XAnimGetAnimTreeSize( tree );
	globalScriptData->numAnimations = numAnims;

	scriptData->animations[0].flags |= 0x101;
	Q_strncpyz( scriptData->animations[0].name, "root", sizeof( scriptData->animations[0].name ) );
	scriptData->animations[0].nameHash = 0;

	for ( i = 1, anim = &scriptData->animations[1]; i < numAnims; i++, anim++ ) {
		listAnim = BG_LoadAnimForAnimIndex( i );
		if ( !listAnim ) {
			anim->flags |= 0x100;
			Q_strncpyz( anim->name, "unused", sizeof( anim->name ) );
			anim->nameHash = 0;
			continue;
		}

		treeAnim.index = i;

		if ( !trap_XAnimIsPrimitive( treeAnim ) ) {
			anim->flags |= 0x001;
			Q_strncpyz( anim->name, listAnim->szAnimName, sizeof( anim->name ) );
			anim->nameHash = listAnim->iNameHash;
			if ( !anim->initialLerp ) {
				anim->initialLerp = -1;
			}
			anim->duration = 0;
			anim->moveSpeed = 0;
			continue;
		}

		Q_strncpyz( anim->name, trap_XAnimGetAnimName( treeAnim ), sizeof( anim->name ) );
		anim->nameHash = BG_StringHashValue( anim->name );
		if ( !anim->initialLerp ) {
			anim->initialLerp = -1;
		}

		anim->duration = trap_XAnimGetLength( (void *)tree, i );
		if ( anim->duration ) {
			trap_XAnimGetRelDelta( treeAnim, deltaRot, deltaPos, 0.0f, 1.0f );
			len = (int)VectorLength( deltaPos );
			if ( len ) {
				anim->moveSpeed = 1000 * len / anim->duration;
			} else {
				anim->moveSpeed = 0;
			}
		} else {
			anim->moveSpeed = 0;
		}

		if ( anim->duration < 500 ) {
			anim->duration = 500;
		}

		if ( trap_XAnimIsLooped( treeAnim ) ) {
			anim->flags |= ANIMFL_LOOPED;
		}
	}

	BG_AnimParseAnimScript( globalScriptData, NULL, NULL );
	BG_SetupAnimNoteTypes( globalScriptData );
}

/*
=================
BG_ParseConditionBits

  convert the string into a single int containing bit flags, stopping at a ','
  or end of line
=================
*/
void BG_ParseConditionBits( char **text_pp, animStringItem_t *stringTable, int condIndex, int result[2] ) {
	qboolean endFlag = qfalse;
	int indexFound;
	int tempBits[2];
	char currentString[64];
	qboolean minus = qfalse;
	char *token;

	currentString[0] = '\0';
	memset( result, 0, sizeof( result ) );
	memset( tempBits, 0, sizeof( tempBits ) );

	while ( !endFlag ) {
		token = Com_ParseOnLine( text_pp );
		if ( !token || !token[0] ) {
			Com_UngetToken();   // go back to the previous token
			endFlag = qtrue;    // done parsing indexes
			if ( !strlen( currentString ) ) {
				break;
			}
		}

		if ( !Q_stricmp( token, "," ) ) {
			endFlag = qtrue;    // end of indexes
		}

		if ( !Q_stricmp( token, "none" ) ) { // first bit is always the "unused" bit
			Com_BitSet( result, 0 );
			continue;
		}

		if ( !Q_stricmp( token, "none," ) ) {    // first bit is always the "unused" bit
			Com_BitSet( result, 0 );
			endFlag = qtrue;    // end of indexes
			continue;
		}

		if ( !Q_stricmp( token, "NOT" ) ) {
			token = "MINUS"; // NOT is equivalent to MINUS
		}

		if ( !endFlag && Q_stricmp( token, "AND" ) && Q_stricmp( token, "MINUS" ) ) { // must be an index
			// check for a comma (end of indexes)
			if ( token[strlen( token ) - 1] == ',' ) {
				endFlag = qtrue;
				token[strlen( token ) - 1] = '\0';
			}
			// append this to the currentString
			if ( strlen( currentString ) ) {
				Q_strcat( currentString, sizeof( currentString ), " " );
			}
			Q_strcat( currentString, sizeof( currentString ), token );
		}

		if ( !Q_stricmp( token, "AND" ) || !Q_stricmp( token, "MINUS" ) || endFlag ) {
			// process the currentString
			if ( !strlen( currentString ) ) {
				if ( endFlag ) {
					BG_AnimParseError( "BG_ParseConditionBits: unexpected end of condition" );
				} else {
					// check for minus indexes to follow
					if ( !Q_stricmp( token, "MINUS" ) ) {
						minus = qtrue;
						continue;
					}
					BG_AnimParseError( "BG_ParseConditionBits: unexpected '%s'", token );
				}
			}
			if ( !Q_stricmp( currentString, "all" ) ) {
				tempBits[0] = ~0x0;
				tempBits[1] = ~0x0;
			} else {
				// first check this string with our defines
				indexFound = BG_IndexForString( currentString, defineStr[condIndex], qtrue );
				if ( indexFound >= 0 ) {
					// we have precalculated the bitflags for the defines
					tempBits[0] = defineBits[condIndex][indexFound][0];
					tempBits[1] = defineBits[condIndex][indexFound][1];
				} else {
					// convert the string into an index
					indexFound = BG_IndexForString( currentString, stringTable, qfalse );
					// convert the index into a bitflag
					Com_BitSet( tempBits, indexFound );
				}
			}
			// perform operation
			if ( minus ) {    // subtract
				result[0] &= ~tempBits[0];
				result[1] &= ~tempBits[1];
			} else {        // add
				result[0] |= tempBits[0];
				result[1] |= tempBits[1];
			}
			// clear the currentString
			currentString[0] = '\0';
			// check for minus indexes to follow
			if ( !Q_stricmp( token, "MINUS" ) ) {
				minus = qtrue;
			}
		}
	}
}

/*
=================
BG_ParseConditions

  returns qtrue if everything went ok, error drops otherwise
=================
*/
qboolean BG_ParseConditions( char **text_pp, animScriptItem_t *scriptItem ) {
	int conditionIndex, conditionValue[2];
	char    *token;

	conditionValue[0] = 0;
	conditionValue[1] = 0;

	while ( 1 ) {
		token = Com_ParseOnLine( text_pp );
		if ( !token || !token[0] ) {
			break;
		}

		// special case, "default" has no conditions
		if ( !Q_stricmp( token, "default" ) ) {
			return qtrue;
		}

		conditionIndex = BG_IndexForString( token, animConditionsStr, qfalse );

		switch ( animConditionsTable[conditionIndex].type ) {
		case ANIM_CONDTYPE_BITFLAGS:
			BG_ParseConditionBits( text_pp, animConditionsTable[conditionIndex].values, conditionIndex, conditionValue );
			break;
		case ANIM_CONDTYPE_VALUE:
			if ( animConditionsTable[conditionIndex].values ) {
				token = Com_ParseOnLine( text_pp );
				if ( !token || !token[0] ) {
					BG_AnimParseError( "BG_ParseConditions: expected condition value, found end of line" );
				}
				// check for a comma (condition divider)
				if ( token[strlen( token ) - 1] == ',' ) {
					token[strlen( token ) - 1] = '\0';
				}
				conditionValue[0] = BG_IndexForString( token, animConditionsTable[conditionIndex].values, qfalse );
			} else {
				conditionValue[0] = 1;  // not used, just check for a positive condition
			}
			break;
		default:
			break;
		}

		// now append this condition to the item
		scriptItem->conditions[scriptItem->numConditions].index = conditionIndex;
		scriptItem->conditions[scriptItem->numConditions].value[0] = conditionValue[0];
		scriptItem->conditions[scriptItem->numConditions].value[1] = conditionValue[1];
		scriptItem->numConditions++;
	}

	if ( scriptItem->numConditions == 0 ) {
		BG_AnimParseError( "BG_ParseConditions: no conditions found" );
	}

	return qtrue;
}

/*
=================
BG_ParseCommands

  Also gives the animations what the client derives from them later: the
  movetypes, the ladder/strafe/firing/death flags and the blendtime.  Not while
  the animation list is being built.
=================
*/
void BG_ParseCommands( char **input, animScriptItem_t *scriptItem, animScriptData_t *scriptData ) {
	char    *token;
	animScriptCommand_t *command = NULL;
	animation_t *anim;
	int partIndex = 0;
	qboolean found;
	int i;

	for ( ;; ) {
		// parse the body part
		token = ( partIndex < 1 ) ? Com_Parse( input ) : Com_ParseOnLine( input );
		if ( !token || !token[0] ) {
			break;
		}
		if ( !Q_stricmp( token, "}" ) ) {
			// unget the bracket and get out of here
			*input -= strlen( token );
			break;
		}

		// new command?
		if ( partIndex == 0 ) {
			// have we exceeded the maximum number of commands?
			if ( scriptItem->numCommands >= MAX_ANIMSCRIPT_ANIMCOMMANDS ) {
				BG_AnimParseError( "BG_ParseCommands: exceeded maximum number of animations (%i)", MAX_ANIMSCRIPT_ANIMCOMMANDS );
			}
			command = &scriptItem->commands[scriptItem->numCommands++];
			memset( command, 0, sizeof( command ) );
		}

		command->bodyPart[partIndex] = BG_IndexForString( token, animBodyPartsStr, qtrue );
		if ( command->bodyPart[partIndex] > 0 ) {
			// parse the animation
			token = Com_ParseOnLine( input );
			if ( !token || !token[0] ) {
				BG_AnimParseError( "BG_ParseCommands: expected animation" );
			}
			command->animIndex[partIndex] = BG_AnimationIndexForString( token );
			command->animDuration[partIndex] = scriptData->animations[command->animIndex[partIndex]].duration;
			anim = &scriptData->animations[command->animIndex[partIndex]];

			if ( !globalAnims ) {
				// if this is a locomotion, set the movetype of the animation so we can
				// reverse engineer the movetype from the animation, on the client
				if ( parseMovetype != ANIM_MT_UNUSED && command->bodyPart[partIndex] != ANIM_BP_TORSO ) {
					anim->movetype |= 1 << parseMovetype;

					if ( parseMovetype == ANIM_MT_CLIMBUP || parseMovetype == ANIM_MT_CLIMBDOWN ) {
						if ( scriptData->animations[command->animIndex[partIndex]].moveSpeed ) {
							scriptData->animations[command->animIndex[partIndex]].flags |= ANIMFL_LADDER;
						}
					}

					for ( i = 0; i < scriptItem->numConditions; i++ ) {
						if ( scriptItem->conditions[i].index != ANIM_COND_STRAFING ) {
							continue;
						}
						if ( scriptItem->conditions[i].value[0] == STRAFING_LEFT ) {
							scriptData->animations[command->animIndex[partIndex]].flags |= ANIMFL_STRAFELEFT;
						} else if ( scriptItem->conditions[i].value[0] == STRAFING_RIGHT ) {
							scriptData->animations[command->animIndex[partIndex]].flags |= ANIMFL_STRAFERIGHT;
						}
						break;
					}
				}
				// if this is a fireweapon event, then this is a firing animation
				if ( parseEvent == ANIM_ET_FIREWEAPON ) {
					scriptData->animations[command->animIndex[partIndex]].flags |= ANIMFL_FIRING;
					scriptData->animations[command->animIndex[partIndex]].initialLerp = 30;
				} else if ( parseEvent == ANIM_ET_DEATH ) {
					scriptData->animations[command->animIndex[partIndex]].moveSpeed = 0;
					scriptData->animations[command->animIndex[partIndex]].flags |= ANIMFL_DEATH;
				}
			}

			// check for parameters attached to this animation instance
			do {
				found = qfalse;
				token = Com_ParseOnLine( input );
				if ( token && token[0] ) {
					if ( !Q_stricmp( token, "duration" ) ) {
						found = qtrue;
						token = Com_ParseOnLine( input );
						if ( !token || !token[0] ) {
							BG_AnimParseError( "BG_ParseCommands: expected duration value" );
						}
						command->animDuration[partIndex] = atoi( token );
					} else if ( !Q_stricmp( token, "turretanim" ) ) {
						found = qtrue;
						if ( !globalAnims ) {
							scriptData->animations[command->animIndex[partIndex]].flags |= ANIMFL_TURRET;
						}
						if ( command->bodyPart[partIndex] != ANIM_BP_BOTH ) {
							BG_AnimParseError( "BG_ParseCommands: Turret animations can only be played on the 'both' body part" );
						}
					} else if ( !Q_stricmp( token, "blendtime" ) ) {
						found = qtrue;
						token = Com_ParseOnLine( input );
						if ( !token || !token[0] ) {
							BG_AnimParseError( "BG_ParseCommands: expected blendtime value" );
						}
						if ( !globalAnims ) {
							scriptData->animations[command->animIndex[partIndex]].initialLerp = atoi( token );
						}
					} else {
						Com_UngetToken();
					}
				} else {
					Com_UngetToken();
				}
			} while ( found );

			if ( command->bodyPart[partIndex] != ANIM_BP_BOTH && partIndex++ < 1 ) {
				continue;   // allow parsing of another bodypart
			}
		} else {
			// unget the token
			*input -= strlen( token );
		}

		// parse optional parameters (sounds, etc)
		while ( 1 ) {
			token = Com_ParseOnLine( input );
			if ( !token || !token[0] ) {
				break;
			}

			if ( !Q_stricmp( token, "sound" ) ) {
				token = Com_ParseOnLine( input );
				if ( !token || !token[0] ) {
					BG_AnimParseError( "BG_ParseCommands: expected sound" );
				}
				// NOTE: only sound scripts are supported at this stage
				if ( strstr( token, ".wav" ) ) {
					BG_AnimParseError( "BG_ParseCommands: wav files not supported, only sound scripts" );
				}
				command->soundIndex = globalScriptData->soundIndex( token );
			} else {
				// unknown??
				BG_AnimParseError( "BG_ParseCommands: unknown parameter '%s'", token );
			}
		}

		partIndex = 0;
	}
}

/*
=================
BG_AnimParseAnimScript

  Parse the animation script for this model, converting it into run-time
  structures
=================
*/

typedef enum {
	PARSEMODE_DEFINES,
	PARSEMODE_ANIMATION,
	PARSEMODE_CANNED_ANIMATIONS,
	PARSEMODE_STATECHANGES,
	PARSEMODE_EVENTS
} animScriptParseMode_t;

static animStringItem_t animParseModesStr[] = {
	{"defines", -1},
	{"animations", -1},
	{"canned_animations", -1},
	{"statechanges", -1},
	{"events", -1},

	{NULL, -1},
};

void BG_AnimParseAnimScript( animScriptData_t *scriptData, loadAnim_t *anims, int *numAnims ) {
	#define MAX_INDENT_LEVELS   3

	char    *text_p, *token;
	animScriptParseMode_t parseMode;
	animScript_t        *currentScript;
	animScriptItem_t tempScriptItem;
	animScriptItem_t *currentScriptItem = NULL;
	int indexes[MAX_INDENT_LEVELS], indentLevel, oldState, newParseMode;
	int i, defineType;
	fileHandle_t f;
	int len;

	// the script is read once and kept for the life of the module
	if ( !animScriptLoaded ) {
		len = trap_FS_FOpenFile( globalFilename, &f, FS_READ );
		if ( len <= 0 ) {
			Com_Error( ERR_DROP, "\x15" "Couldn't load player animation script %s\n", globalFilename );
		}
		if ( len >= sizeof( globalScriptText ) - 1 ) {
			Com_Error( ERR_DROP, "\x15" "Couldn't load player animation script %s\n", globalFilename );
		}
		trap_FS_Read( globalScriptText, len, f );
		globalScriptText[len] = 0;
		trap_FS_FCloseFile( f );
		animScriptLoaded = qtrue;
	}

	// the scriptData passed into here must be the one this binary is using
	globalScriptData = scriptData;
	globalAnims = anims;
	globalNumAnims = numAnims;

	// start at the defines
	parseMode = PARSEMODE_DEFINES;

	BG_InitWeaponStrings();

	// init the global defines
	memset( defineStr, 0, sizeof( defineStr ) );
	memset( defineStrings, 0, sizeof( defineStrings ) );
	memset( numDefines, 0, sizeof( numDefines ) );
	defineStringsOffset = 0;

	for ( i = 0; i < MAX_INDENT_LEVELS; i++ )
		indexes[i] = -1;
	indentLevel = 0;
	currentScript = NULL;

	text_p = globalScriptText;
	Com_BeginParseSession( "BG_AnimParseAnimScript" );

	while ( 1 ) {
		token = Com_Parse( &text_p );
		if ( !token || !token[0] ) {
			if ( indentLevel ) {
				BG_AnimParseError( "BG_AnimParseAnimScript: unexpected end of file: %s" );
			}
			break;
		}

		// check for a new section
		newParseMode = BG_IndexForString( token, animParseModesStr, qtrue );
		if ( newParseMode >= 0 ) {
			if ( indentLevel ) {
				BG_AnimParseError( "BG_AnimParseAnimScript: unexpected '%s'", token );
			}

			parseMode = newParseMode;
			parseMovetype = ANIM_MT_UNUSED;
			parseEvent = -1;
			continue;
		}

		switch ( parseMode ) {
		case PARSEMODE_DEFINES:

			if ( !Q_stricmp( token, "set" ) ) {
				// read in the define type
				token = Com_ParseOnLine( &text_p );
				if ( !token || !token[0] ) {
					BG_AnimParseError( "BG_AnimParseAnimScript: expected condition type string" );
				}
				defineType = BG_IndexForString( token, animConditionsStr, qfalse );
				if ( animConditionsTable[defineType].type != ANIM_CONDTYPE_BITFLAGS ) {
					BG_AnimParseError( "BG_AnimParseAnimScript: can not make a define of type '%s'", token );
				}

				// read in the define
				token = Com_ParseOnLine( &text_p );
				if ( !token || !token[0] ) {
					BG_AnimParseError( "BG_AnimParseAnimScript: expected condition define string" );
				}

				// copy the define to the strings list
				defineStr[defineType][numDefines[defineType]].string =
					BG_CopyStringIntoBuffer( token, defineStrings, sizeof( defineStrings ), &defineStringsOffset );
				defineStr[defineType][numDefines[defineType]].hash =
					BG_StringHashValue( defineStr[defineType][numDefines[defineType]].string );

				// expecting an =
				token = Com_ParseOnLine( &text_p );
				if ( !token ) {
					BG_AnimParseError( "BG_AnimParseAnimScript: expected '=', found end of line" );
				}
				if ( Q_stricmp( token, "=" ) ) {
					BG_AnimParseError( "BG_AnimParseAnimScript: expected '=', found '%s'", token );
				}

				// parse the bits
				BG_ParseConditionBits( &text_p, animConditionsTable[defineType].values, defineType,
									   defineBits[defineType][numDefines[defineType]] );
				numDefines[defineType]++;
			}

			break;

		case PARSEMODE_ANIMATION:
		case PARSEMODE_CANNED_ANIMATIONS:

			if ( !Q_stricmp( token, "{" ) ) {
				// about to increment indent level, check that we have enough information to do this
				if ( indentLevel >= MAX_INDENT_LEVELS ) { // too many indentations
					BG_AnimParseError( "BG_AnimParseAnimScript: unexpected '%s'", token );
				}
				if ( indexes[indentLevel] < 0 ) {     // we havent found out what this new group is yet
					BG_AnimParseError( "BG_AnimParseAnimScript: unexpected '%s'", token );
				}
				indentLevel++;
			} else if ( !Q_stricmp( token, "}" ) ) {
				// reduce the indentLevel
				indentLevel--;
				if ( indentLevel < 0 ) {
					BG_AnimParseError( "BG_AnimParseAnimScript: unexpected '%s'", token );
				}
				if ( indentLevel == 1 ) {
					currentScript = NULL;
				}
				// make sure we read a new index before next indent
				indexes[indentLevel] = -1;
			} else if ( indentLevel == 0 && indexes[indentLevel] < 0 ) {
				if ( Q_stricmp( token, "state" ) ) {
					BG_AnimParseError( "BG_AnimParseAnimScript: expected 'state'" );
				}

				// read in the state type
				token = Com_ParseOnLine( &text_p );
				if ( !token ) {
					BG_AnimParseError( "BG_AnimParseAnimScript: expected state type" );
				}
				indexes[indentLevel] = BG_IndexForString( token, animStateStr, qfalse );

				// check for the open bracket
				token = Com_Parse( &text_p );
				if ( !token || Q_stricmp( token, "{" ) ) {
					BG_AnimParseError( "BG_AnimParseAnimScript: expected '{'" );
				}
				indentLevel++;
			} else if ( indentLevel == 1 && indexes[indentLevel] < 0 ) {
				// we are expecting a movement type
				indexes[indentLevel] = BG_IndexForString( token, animMoveTypesStr, qfalse );
				if ( parseMode == PARSEMODE_ANIMATION ) {
					currentScript = &scriptData->scriptAnims[indexes[0]][indexes[1]];
					parseMovetype = indexes[1];
				} else if ( parseMode == PARSEMODE_CANNED_ANIMATIONS ) {
					currentScript = &scriptData->scriptCannedAnims[indexes[0]][indexes[1]];
				}
				memset( currentScript, 0, sizeof( *currentScript ) );
			} else if ( indentLevel == 2 && indexes[indentLevel] < 0 ) {
				// we are expecting a condition specifier
				// move the text_p backwards so we can read in the last token again
				text_p -= strlen( token );
				// sanity check that
				if ( Q_strncmp( text_p, token, strlen( token ) ) ) {
					BG_AnimParseError( "BG_AnimParseAnimScript: internal error" );
				}
				memset( &tempScriptItem, 0, sizeof( tempScriptItem ) );
				indexes[indentLevel] = BG_ParseConditions( &text_p, &tempScriptItem );
				// do we have enough room in this script for another item?
				if ( currentScript->numItems >= MAX_ANIMSCRIPT_ITEMS ) {
					BG_AnimParseError( "BG_AnimParseAnimScript: exceeded maximum items per script (%i)", MAX_ANIMSCRIPT_ITEMS );
				}
				// are there enough items left in the global list?
				if ( scriptData->numScriptItems >= MAX_ANIMSCRIPT_ITEMS_PER_MODEL ) {
					BG_AnimParseError( "BG_AnimParseAnimScript: exceeded maximum global items (%i)", MAX_ANIMSCRIPT_ITEMS_PER_MODEL );
				}
				// it was parsed ok, so grab an item from the global list to use
				currentScript->items[currentScript->numItems] = &scriptData->scriptItems[scriptData->numScriptItems++];
				currentScriptItem = currentScript->items[currentScript->numItems];
				currentScript->numItems++;
				// copy the data across from the temp script item
				*currentScriptItem = tempScriptItem;
			} else if ( indentLevel == 3 ) {
				// we are reading the commands, so parse this line as if it were a command
				text_p -= strlen( token );
				if ( Q_strncmp( text_p, token, strlen( token ) ) ) {
					BG_AnimParseError( "BG_AnimParseAnimScript: internal error" );
				}
				BG_ParseCommands( &text_p, currentScriptItem, scriptData );
			} else {
				// huh ??
				BG_AnimParseError( "BG_AnimParseAnimScript: unexpected '%s'", token );
			}

			break;

		case PARSEMODE_STATECHANGES:
		case PARSEMODE_EVENTS:

			if ( !Q_stricmp( token, "{" ) ) {
				if ( indentLevel >= MAX_INDENT_LEVELS ) { // too many indentations
					BG_AnimParseError( "BG_AnimParseAnimScript: unexpected '%s'", token );
				}
				if ( indexes[indentLevel] < 0 ) {     // we havent found out what this new group is yet
					BG_AnimParseError( "BG_AnimParseAnimScript: unexpected '%s'", token );
				}
				indentLevel++;
			} else if ( !Q_stricmp( token, "}" ) ) {
				indentLevel--;
				if ( indentLevel < 0 ) {
					BG_AnimParseError( "BG_AnimParseAnimScript: unexpected '%s'", token );
				}
				if ( indentLevel == 0 ) {
					currentScript = NULL;
				}
				indexes[indentLevel] = -1;
			} else if ( indentLevel == 0 && indexes[indentLevel] < 0 ) {
				if ( parseMode == PARSEMODE_STATECHANGES ) {
					if ( Q_stricmp( token, "statechange" ) ) {
						BG_AnimParseError( "BG_AnimParseAnimScript: expected 'statechange', got '%s'", token );
					}

					// read in the old state type
					token = Com_ParseOnLine( &text_p );
					if ( !token ) {
						BG_AnimParseError( "BG_AnimParseAnimScript: expected <state type>" );
					}
					oldState = BG_IndexForString( token, animStateStr, qfalse );

					// read in the new state type
					token = Com_ParseOnLine( &text_p );
					if ( !token ) {
						BG_AnimParseError( "BG_AnimParseAnimScript: expected <state type>" );
					}
					indexes[indentLevel] = BG_IndexForString( token, animStateStr, qfalse );

					currentScript = &scriptData->scriptStateChange[oldState][indexes[indentLevel]];

					// check for the open bracket
					token = Com_Parse( &text_p );
					if ( !token || Q_stricmp( token, "{" ) ) {
						BG_AnimParseError( "BG_AnimParseAnimScript: expected '{'" );
					}
					indentLevel++;
				} else {
					// read in the event type
					indexes[indentLevel] = BG_IndexForString( token, animEventTypesStr, qfalse );
					currentScript = &scriptData->scriptEvents[indexes[0]];

					parseEvent = indexes[indentLevel];
				}

				memset( currentScript, 0, sizeof( *currentScript ) );
			} else if ( indentLevel == 1 && indexes[indentLevel] < 0 ) {
				// we are expecting a condition specifier
				text_p -= strlen( token );
				if ( Q_strncmp( text_p, token, strlen( token ) ) ) {
					BG_AnimParseError( "BG_AnimParseAnimScript: internal error" );
				}
				memset( &tempScriptItem, 0, sizeof( tempScriptItem ) );
				indexes[indentLevel] = BG_ParseConditions( &text_p, &tempScriptItem );
				if ( currentScript->numItems >= MAX_ANIMSCRIPT_ITEMS ) {
					BG_AnimParseError( "BG_AnimParseAnimScript: exceeded maximum items per script (%i)", MAX_ANIMSCRIPT_ITEMS );
				}
				if ( scriptData->numScriptItems >= MAX_ANIMSCRIPT_ITEMS_PER_MODEL ) {
					BG_AnimParseError( "BG_AnimParseAnimScript: exceeded maximum global items (%i)", MAX_ANIMSCRIPT_ITEMS_PER_MODEL );
				}
				currentScript->items[currentScript->numItems] = &scriptData->scriptItems[scriptData->numScriptItems++];
				currentScriptItem = currentScript->items[currentScript->numItems];
				currentScript->numItems++;
				*currentScriptItem = tempScriptItem;
			} else if ( indentLevel == 2 ) {
				text_p -= strlen( token );
				if ( Q_strncmp( text_p, token, strlen( token ) ) ) {
					BG_AnimParseError( "BG_AnimParseAnimScript: internal error" );
				}
				BG_ParseCommands( &text_p, currentScriptItem, scriptData );
			} else {
				// huh ??
				BG_AnimParseError( "BG_AnimParseAnimScript: unexpected '%s'", token );
			}

			break;

		default:
			break;
		}
	}

	globalFilename = NULL;

	Com_EndParseSession();
}

//------------------------------------------------------------------------
//
// run-time gameplay functions, these are called during gameplay, so they must be
// cpu efficient.
//

/*
===============
BG_EvaluateConditions

  returns qfalse if the set of conditions fails, qtrue otherwise
===============
*/
qboolean BG_EvaluateConditions( clientInfo_t *ci, animScriptItem_t *scriptItem ) {
	int i;
	animScriptCondition_t *cond;

	for ( i = 0, cond = scriptItem->conditions; i < scriptItem->numConditions; i++, cond++ ) {
		switch ( animConditionsTable[cond->index].type ) {
		case ANIM_CONDTYPE_BITFLAGS:
			if ( !( ci->clientConditions[cond->index][0] & cond->value[0] ) &&
				 !( ci->clientConditions[cond->index][1] & cond->value[1] ) ) {
				return qfalse;
			}
			break;
		case ANIM_CONDTYPE_VALUE:
			if ( !( ci->clientConditions[cond->index][0] == cond->value[0] ) ) {
				return qfalse;
			}
			break;
		default:
			break;
		}
	}

	// all conditions must have passed
	return qtrue;
}

/*
===============
BG_FirstValidItem

  scroll through the script items, returning the first script found to pass all
  conditions

  returns NULL if no match found
===============
*/
animScriptItem_t *BG_FirstValidItem( int client, animScript_t *script ) {
	animScriptItem_t **ppScriptItem;
	int i;

	for ( i = 0, ppScriptItem = script->items; i < script->numItems; i++, ppScriptItem++ ) {
		if ( BG_EvaluateConditions( &bgs.clientinfo[client], *ppScriptItem ) ) {
			return *ppScriptItem;
		}
	}

	return NULL;
}

/*
===============
BG_PlayAnim
===============
*/
int BG_PlayAnim( playerState_t *ps, int animNum, animBodyPart_t bodyPart, int forceDuration,
				 qboolean setTimer, qboolean isContinue, qboolean force ) {
	int duration;
	qboolean wasSet = qfalse;

	if ( forceDuration ) {
		duration = forceDuration;
	} else {
		duration = globalScriptData->animations[animNum].duration + 50;   // account for lerping between anims
	}

	switch ( bodyPart ) {
	case ANIM_BP_BOTH:
	case ANIM_BP_LEGS:

		if ( ps->legsTimer < 50 || force ) {
			if ( !isContinue || ( ps->legsAnim & ~ANIM_TOGGLEBIT ) != animNum ) {
				wasSet = qtrue;
				ps->legsAnim = ( ( ps->legsAnim & ANIM_TOGGLEBIT ) ^ ANIM_TOGGLEBIT ) | animNum;
				if ( setTimer ) {
					ps->legsTimer = duration;
				}
			} else if ( setTimer && ( globalScriptData->animations[animNum].flags & ANIMFL_LOOPED ) ) {
				ps->legsTimer = duration;
			}
		}

		if ( bodyPart != ANIM_BP_BOTH ) {
			break;
		}
		animNum = 0;    // fall through

	case ANIM_BP_TORSO:

		if ( ps->torsoTimer < 50 || force ) {
			if ( !isContinue || ( ps->torsoAnim & ~ANIM_TOGGLEBIT ) != animNum ) {
				ps->torsoAnim = ( ( ps->torsoAnim & ANIM_TOGGLEBIT ) ^ ANIM_TOGGLEBIT ) | animNum;
				if ( setTimer ) {
					ps->torsoTimer = duration;
				}
			} else if ( setTimer && ( globalScriptData->animations[animNum].flags & ANIMFL_LOOPED ) ) {
				ps->torsoTimer = duration;
			}
		}

		break;
	default:
		break;
	}

	if ( !wasSet ) {
		return -1;
	}

	return duration;
}

/*
===============
BG_PlayAnimName
===============
*/
int BG_PlayAnimName( playerState_t *ps, char *animName, animBodyPart_t bodyPart,
					 qboolean setTimer, qboolean isContinue, qboolean force ) {
	return BG_PlayAnim( ps, BG_AnimationIndexForString( animName ), bodyPart, 0, setTimer, isContinue, force );
}

/*
===============
BG_ExecuteCommand

  returns the duration of the animation, -1 if no anim was set
===============
*/
int BG_ExecuteCommand( playerState_t *ps, animScriptCommand_t *scriptCommand,
					   qboolean setTimer, qboolean isContinue, qboolean force ) {
	int duration = -1;
	qboolean playedLegsAnim = qfalse;

	if ( scriptCommand->bodyPart[0] ) {
		duration = scriptCommand->animDuration[0] + 50;
		if ( scriptCommand->bodyPart[0] == ANIM_BP_LEGS || scriptCommand->bodyPart[0] == ANIM_BP_BOTH ) {
			playedLegsAnim = ( BG_PlayAnim( ps, scriptCommand->animIndex[0], scriptCommand->bodyPart[0],
											duration, setTimer, isContinue, force ) > -1 );
		} else {
			BG_PlayAnim( ps, scriptCommand->animIndex[0], scriptCommand->bodyPart[0],
						 duration, setTimer, isContinue, force );
		}
	}
	if ( scriptCommand->bodyPart[1] ) {
		duration = scriptCommand->animDuration[0] + 50;
		if ( scriptCommand->bodyPart[0] == ANIM_BP_LEGS || scriptCommand->bodyPart[0] == ANIM_BP_BOTH ) {
			playedLegsAnim = ( BG_PlayAnim( ps, scriptCommand->animIndex[1], scriptCommand->bodyPart[1],
											duration, setTimer, isContinue, force ) > -1 );
		} else {
			BG_PlayAnim( ps, scriptCommand->animIndex[1], scriptCommand->bodyPart[1],
						 duration, setTimer, isContinue, force );
		}
	}

	if ( scriptCommand->soundIndex ) {
		// playSound takes the sound alias name
		globalScriptData->playSound( ps->clientNum, (const char *)scriptCommand->soundIndex );
	}

	if ( !playedLegsAnim ) {
		return -1;
	}

	return duration;
}

/*
================
BG_AnimScriptAnimation

  runs the normal locomotive animations

  returns 1 if an animation was set, -1 if no animation was found, 0 otherwise
================
*/
int BG_AnimScriptAnimation( playerState_t *ps, aistateEnum_t state, scriptAnimMoveTypes_t movetype,
							qboolean isContinue ) {
	animScript_t        *script = NULL;
	animScriptItem_t    *scriptItem = NULL;
	animScriptCommand_t *scriptCommand;

	if ( ps->pm_type >= PM_DEAD ) {
		return -1;
	}

	// try finding a match in all states below the given state
	while ( !scriptItem && state >= 0 ) {
		script = &globalScriptData->scriptAnims[state][movetype];
		if ( !script->numItems ) {
			state--;
			continue;
		}
		// find the first script item, that passes all the conditions for this event
		scriptItem = BG_FirstValidItem( ps->clientNum, script );
		if ( !scriptItem ) {
			state--;
			continue;
		}
	}

	if ( !scriptItem ) {
		return -1;
	}
	if ( !scriptItem->numCommands ) {
		return -1;
	}

	// save this as our current movetype
	BG_UpdateConditionValue( ps->clientNum, ANIM_COND_MOVETYPE, movetype, qtrue );

	// pick the correct animation for this character (animations must be constant for
	// each character, otherwise they'll constantly change)
	scriptCommand = &scriptItem->commands[ps->clientNum % scriptItem->numCommands];

	// run it
	return ( BG_ExecuteCommand( ps, scriptCommand, qfalse, isContinue, qfalse ) != -1 );
}

/*
================
BG_AnimScriptStateChange

  returns the duration in milliseconds that this model should be paused.  -1 if
  no anim found
================
*/
int BG_AnimScriptStateChange( playerState_t *ps, aistateEnum_t newState, aistateEnum_t oldState ) {
	animScript_t        *script;
	animScriptItem_t    *scriptItem;
	animScriptCommand_t *scriptCommand;

	if ( ps->pm_type >= PM_DEAD ) {
		return -1;
	}

	script = &globalScriptData->scriptStateChange[oldState][newState];
	if ( !script->numItems ) {
		return -1;
	}

	// find the first script item, that passes all the conditions for this event
	scriptItem = BG_FirstValidItem( ps->clientNum, script );
	if ( !scriptItem ) {
		return -1;
	}
	if ( !scriptItem->numCommands ) {
		return -1;
	}

	// pick a random command
	scriptCommand = &scriptItem->commands[rand() % scriptItem->numCommands];

	// run it
	return BG_ExecuteCommand( ps, scriptCommand, qtrue, qfalse, qfalse );
}

/*
================
BG_AnimScriptEvent

  returns the duration in milliseconds that this model should be paused.  -1 if
  no event found
================
*/
int BG_AnimScriptEvent( playerState_t *ps, scriptAnimEventTypes_t event, qboolean isContinue,
						qboolean force ) {
	animScript_t        *script;
	animScriptItem_t    *scriptItem;
	animScriptCommand_t *scriptCommand;

	if ( event != ANIM_ET_DEATH && ps->pm_type >= PM_DEAD ) {
		return -1;
	}

	script = &globalScriptData->scriptEvents[event];
	if ( !script->numItems ) {
		return -1;
	}

	// find the first script item, that passes all the conditions for this event
	scriptItem = BG_FirstValidItem( ps->clientNum, script );
	if ( !scriptItem ) {
		return -1;
	}
	if ( !scriptItem->numCommands ) {
		return -1;
	}

	// pick a random command
	scriptCommand = &scriptItem->commands[rand() % scriptItem->numCommands];

	// run it
	return BG_ExecuteCommand( ps, scriptCommand, qtrue, isContinue, force );
}

/*
===============
BG_GetAnimString
===============
*/
char *BG_GetAnimString( int anim ) {
	if ( anim >= (unsigned int)globalScriptData->numAnimations ) {
		BG_AnimParseError( "BG_GetAnimString: anim index is out of range" );
	}

	return globalScriptData->animations[anim].name;
}

/*
==============
BG_UpdateConditionValue
==============
*/
void BG_UpdateConditionValue( int client, int condition, int value, qboolean checkConversion ) {
	if ( checkConversion ) {
		// we may need to convert to bitflags
		if ( animConditionsTable[condition].type == ANIM_CONDTYPE_BITFLAGS ) {
			// we want the explicit value passed in, and COM_BitSet ORs on top of
			// whatever is there, so clear it first
			bgs.clientinfo[client].clientConditions[condition][0] = 0;
			bgs.clientinfo[client].clientConditions[condition][1] = 0;

			Com_BitSet( bgs.clientinfo[client].clientConditions[condition], value );
			return;
		}
	}

	bgs.clientinfo[client].clientConditions[condition][0] = value;
}

/*
==============
BG_GetConditionValue
==============
*/
int BG_GetConditionValue( clientInfo_t *ci, int condition, qboolean checkConversion ) {
	int value, i;

	value = ci->clientConditions[condition][0];

	if ( checkConversion ) {
		// we may need to convert to a value
		if ( animConditionsTable[condition].type == ANIM_CONDTYPE_BITFLAGS ) {
			for ( i = 0; i < 8 * sizeof( ci->clientConditions[0] ); i++ ) {
				if ( Com_BitCheck( ci->clientConditions[condition], i ) ) {
					return i;
				}
			}
			// nothing found
			return 0;
		}
	}

	return value;
}

/*
================
BG_GetAnimScriptEvent

  returns the animation index the event would play, -1 if no event found
================
*/
int BG_GetAnimScriptEvent( playerState_t *ps, scriptAnimEventTypes_t event ) {
	animScript_t        *script;
	animScriptItem_t    *scriptItem;
	animScriptCommand_t *scriptCommand;

	if ( event != ANIM_ET_DEATH && ps->pm_type >= PM_DEAD ) {
		return -1;
	}

	script = &globalScriptData->scriptEvents[event];
	if ( !script->numItems ) {
		return -1;
	}

	scriptItem = BG_FirstValidItem( ps->clientNum, script );
	if ( !scriptItem ) {
		return -1;
	}
	if ( !scriptItem->numCommands ) {
		return -1;
	}

	scriptCommand = &scriptItem->commands[rand() % scriptItem->numCommands];

	return scriptCommand->animIndex[0];
}

/*
===============
BG_GetAnimationForIndex

  returns the animation_t for the given index
===============
*/
animation_t *BG_GetAnimationForIndex( int index ) {
	if ( index >= (unsigned int)globalScriptData->numAnimations ) {
		Com_Error( ERR_DROP, "\x15" "BG_GetAnimationForIndex: index out of bounds" );
	}

	return &globalScriptData->animations[index];
}

/*
=================
BG_AnimUpdatePlayerStateConditions

  Sets the conditions known from the player state.  Crouching is handled by
  BG_AnimPlayerConditions, from the entity state.
=================
*/
void BG_AnimUpdatePlayerStateConditions( pmove_t *pmove ) {
	playerState_t *ps = pmove->ps;

	// WEAPON
	BG_UpdateConditionValue( ps->clientNum, ANIM_COND_WEAPONS, ps->weapon, qtrue );

	// WEAPONCLASS
	BG_UpdateConditionValue( ps->clientNum, ANIM_COND_WEAPONCLASS,
							 BG_GetInfoForWeapon( ps->weapon )->weaponClass, qtrue );

	// WEAPON_POSITION
	if ( ps->eFlags & EF_AIMING_DOWN_SIGHT ) {
		BG_UpdateConditionValue( ps->clientNum, ANIM_COND_WEAPON_POSITION, WEAPON_POSITION_ADS, qtrue );
	} else {
		BG_UpdateConditionValue( ps->clientNum, ANIM_COND_WEAPON_POSITION, WEAPON_POSITION_HIP, qtrue );
	}

	// MOUNTED
	if ( ps->eFlags & EF_TURRET_ACTIVE ) {
		BG_UpdateConditionValue( ps->clientNum, ANIM_COND_MOUNTED, MOUNTED_MG42, qtrue );
	} else {
		BG_UpdateConditionValue( ps->clientNum, ANIM_COND_MOUNTED, MOUNTED_UNUSED, qtrue );
	}

	// UNDERHAND
	BG_UpdateConditionValue( ps->clientNum, ANIM_COND_UNDERHAND, ps->viewangles[0] > 0, qtrue );

	// FIRING
	if ( pmove->cmd.buttons & BUTTON_ATTACK ) {
		BG_UpdateConditionValue( ps->clientNum, ANIM_COND_FIRING, qtrue, qtrue );
	} else {
		BG_UpdateConditionValue( ps->clientNum, ANIM_COND_FIRING, qfalse, qtrue );
	}
}

/*
===============
BG_IsCrouchingAnim

  Idling or walking crouched, the crouched run doesn't count.
===============
*/
qboolean BG_IsCrouchingAnim( clientInfo_t *ci, int anim ) {
	animation_t *animation;

	animation = BG_GetAnimationForIndex( anim & ~ANIM_TOGGLEBIT );

	if ( animation->movetype
		 & ( ( 1 << ANIM_MT_IDLECR ) | ( 1 << ANIM_MT_WALKCR ) | ( 1 << ANIM_MT_WALKCRBK ) ) ) {
		return qtrue;
	}
	return qfalse;
}

/*
===============
BG_IsProneAnim
===============
*/
qboolean BG_IsProneAnim( clientInfo_t *ci, int anim ) {
	animation_t *animation;

	animation = BG_GetAnimationForIndex( anim & ~ANIM_TOGGLEBIT );

	return ( animation->movetype
			 & ( ( 1 << ANIM_MT_IDLEPRONE ) | ( 1 << ANIM_MT_WALKPRONE ) | ( 1 << ANIM_MT_WALKPRONEBK ) ) ) != 0;
}

/*
==================
BG_SetNewAnimation

  Switches one slot to a new animation: picks the blend time and hands the anim
  tree the goal weights.
==================
*/
void BG_SetNewAnimation( clientInfo_t *ci, lerpFrame_t *lf, int newAnimation, qboolean corpse ) {
	int oldAnimation;
	animation_t *oldAnim;
	animation_t *anim;
	qboolean isLegs;
	int blendTime;
	scr_anim_t sa;
	XAnimTree *tree;
	float startTime;
	qboolean firstAnim;
	XAnim *anims;
	int cycleTime;
	float cycleLength;
	qboolean setTime;

	blendTime = -1;
	firstAnim = qfalse;
	startTime = 0;
	oldAnim = lf->animation;
	oldAnimation = lf->animationNumber;
	isLegs = ( lf == &ci->legs );
	if ( !oldAnim ) {
		firstAnim = qtrue;
	}

	lf->animationNumber = newAnimation;
	newAnimation &= ~ANIM_TOGGLEBIT;
	if ( newAnimation >= (unsigned int)bgs.animScriptData.numAnimations ) {
		Com_Error( ERR_DROP, "\x15" "Player animation index out of range (%i): %i",
				   bgs.animScriptData.numAnimations, newAnimation );
	}

	tree = ci->pXAnimTree;
	anims = bgs.animScriptData.animTree;
	sa.tree = (unsigned short)Scr_GetAnimsIndex( anims );

	if ( newAnimation ) {
		anim = &bgs.animScriptData.animations[newAnimation];
		lf->animation = anim;
		lf->animationTime = anim->initialLerp;
		if ( isLegs
			 && ( BG_IsCrouchingAnim( ci, newAnimation ) != BG_IsCrouchingAnim( ci, oldAnimation )
				  || BG_IsProneAnim( ci, newAnimation ) != BG_IsProneAnim( ci, oldAnimation ) ) ) {
			// the stance changed under the legs, so blend slowly for a while
			ci->stanceTransitionTime = bg.time + 400;
		}
	} else {
		anim = NULL;
		lf->animation = NULL;
		lf->animationTime = 200;
	}

	if ( firstAnim && isLegs ) {
		// nothing was playing on the legs, so start the new one cold
		lf->animationTime = 0;
	} else {
		if ( !anim || lf->animationTime <= 0 ) {
			if ( anim && anim->moveSpeed ) {
				blendTime = 120;
			} else if ( oldAnim && oldAnim->moveSpeed ) {
				blendTime = 250;
			} else {
				blendTime = 170;
			}
		}
		if ( ci->stanceTransitionTime - bg.time > blendTime ) {
			blendTime = ci->stanceTransitionTime - bg.time;
		}
		if ( lf->animationTime < blendTime ) {
			lf->animationTime = blendTime;
		}
	}

	if ( anim && anim->moveSpeed ) {
		sa.index = newAnimation;
		if ( trap_XAnimIsLooped( sa ) ) {
			sa.index = oldAnimation & ~ANIM_TOGGLEBIT;
			if ( oldAnim && oldAnim->moveSpeed && trap_XAnimIsLooped( sa ) ) {
				// carry the phase of the loop we are leaving
				startTime = trap_XAnimGetTime( tree, BG_ANIM_HANDLE( sa ) );
			} else {
				// phase the loop per client so a row of players does not march in lockstep
				if ( trap_XAnimIsPrimitive( sa ) ) {
					cycleTime = trap_XAnimGetLength( anims, sa.index ) + 200;
				} else {
					cycleTime = 1000;
				}
				cycleLength = cycleTime;
				startTime = (float)( bg.time % cycleTime ) / cycleLength + ci->clientNum * 0.36f;
				startTime -= (int)startTime;
			}
		}
	}

	if ( oldAnim ) {
		sa.index = oldAnimation & ~ANIM_TOGGLEBIT;
		trap_XAnimClearGoalWeight( tree, sa.index,
								   lf->animationTime * 0.001f );
	}

	if ( newAnimation ) {
		if ( !isLegs ) {
			// the weapon hangs off the torso, so its DObj has to be rebuilt
			ci->leftHandGun = 0;
			ci->dobjDirty = 1;
		}

		sa.index = newAnimation;

		if ( anim->flags & ANIMFL_DEATH ) {
			if ( trap_XAnimIsLooped( sa ) ) {
				Com_Error( ERR_DROP, "death animation '%s' is looping", anim->name );
			}
			if ( corpse ) {
				trap_XAnimSetCompleteGoalWeight( tree, BG_ANIM_HANDLE( sa ), 1.0f,
												 lf->animationTime * 0.001f, 1.0f, 0, 0 );
			} else {
				trap_XAnimSetCompleteGoalWeightKnobAll( tree, BG_ANIM_KNOB_HANDLE( sa ), BG_ANIM_KNOB_HANDLE( bgs.rootAnim ),
														1.0f, 0, 1.0f, 0, 0 );
				trap_XAnimSetTime( tree, sa.index, 1.0f );
			}
		} else {
			// only restart the cycle when it is not already playing
			setTime = anim->moveSpeed && trap_XAnimGetWeight( tree, BG_ANIM_HANDLE( sa ) ) == 0.0f;
			trap_XAnimSetCompleteGoalWeight( tree, BG_ANIM_HANDLE( sa ), 1.0f, lf->animationTime * 0.001f,
											 1.0f, anim->noteType, !isLegs );
			if ( setTime ) {
				trap_XAnimSetTime( tree, sa.index, startTime );
			}
		}

		if ( !isLegs ) {
			// hand the torso the whole body and leave the legs tree just alive
			trap_XAnimSetCompleteGoalWeight( tree, BG_ANIM_HANDLE( bgs.animScriptData.torsoAnim ), 1.0f,
											 lf->animationTime * 0.001f, 1.0f,
											 anim->noteType, 0 );
			trap_XAnimSetCompleteGoalWeight( tree, BG_ANIM_HANDLE( bgs.animScriptData.legsAnim ), 0.01f,
											 lf->animationTime * 0.001f, 1.0f,
											 anim->noteType, 0 );
		}
	} else if ( !isLegs ) {
		// no torso animation: give the legs tree the body back
		trap_XAnimSetCompleteGoalWeight( tree, BG_ANIM_HANDLE( bgs.animScriptData.torsoAnim ), 0.0f,
										 lf->animationTime * 0.001f, 1.0f, 0, 0 );
		trap_XAnimSetCompleteGoalWeight( tree, BG_ANIM_HANDLE( bgs.animScriptData.legsAnim ), 1.0f,
										 lf->animationTime * 0.001f, 1.0f, 0, 0 );
	}

	if ( bg_debugAnim.integer == 1 ) {
		Com_Printf( "Anim-%s: %i, %s, (blend time) %i\n", isLegs ? "legs " : "torso", newAnimation,
					bgs.animScriptData.animations[newAnimation].name, lf->animationTime );
	}
}

/*
==================
BG_RunLerpFrameRate

  Drives one animation slot's playback rate from how far the entity actually
  moved since the last frame, so a walk cycle does not slide.
==================
*/
void BG_RunLerpFrameRate( clientInfo_t *ci, lerpFrame_t *lf, entityState_t *es, int newAnimation ) {
	qboolean ladder;
	XAnimTree *tree;
	animation_t *animation;
	int moveSpeed;
	float dist;
	float speed;
	float maxScale;
	float *scale;
	scr_anim_t sa;

	ladder = ( lf->animation && ( lf->animation->flags & ANIMFL_LADDER ) );

	tree = ci->pXAnimTree;
	sa.tree = (unsigned short)Scr_GetAnimsIndex( bgs.animScriptData.animTree );

	if ( newAnimation != lf->animationNumber
		 || ( !lf->animation && ( newAnimation & ~ANIM_TOGGLEBIT ) ) ) {
		BG_SetNewAnimation( ci, lf, newAnimation, ( (unsigned)es->eFlags >> 11 ) & 1 );
	}

	if ( !( newAnimation & ~ANIM_TOGGLEBIT ) ) {
		return;
	}

	animation = lf->animation;
	moveSpeed = animation->moveSpeed;

	if ( !moveSpeed || !lf->oldFrameSnapshotTime ) {
		lf->animSpeedScale = 1.0f;
		lf->oldFrameSnapshotTime = bg.latestSnapshotTime;
		VectorCopy( es->pos.trBase, lf->oldFramePos );
	} else if ( bg.latestSnapshotTime != lf->oldFrameSnapshotTime ) {
		if ( ladder ) {
			dist = fabs( lf->oldFramePos[2] - es->pos.trBase[2] );
		} else {
			dist = VectorDistance( lf->oldFramePos, es->pos.trBase );
		}
		speed = dist / ( ( bg.latestSnapshotTime - lf->oldFrameSnapshotTime ) * 0.001f );
		scale = &lf->animSpeedScale;
		*scale = speed / moveSpeed;

		lf->oldFrameSnapshotTime = bg.latestSnapshotTime;
		VectorCopy( es->pos.trBase, lf->oldFramePos );

		if ( lf->animSpeedScale < 0.1f ) {
			if ( lf->animSpeedScale < 0.01f && ladder ) {
				lf->animSpeedScale = 0.0f;
			} else {
				lf->animSpeedScale = 0.1f;
			}
		} else if ( lf->animSpeedScale > 2.0f ) {
			if ( !( animation->flags & ANIMFL_LADDER ) ) {
				if ( animation->moveSpeed > 150 ) {
					lf->animSpeedScale = 2.0f;
				} else if ( animation->moveSpeed < 20 ) {
					if ( lf->animSpeedScale > 3.0f ) {
						lf->animSpeedScale = 3.0f;
					}
				} else {
					// 3.0 at 20 units/sec falling to 2.0 at 150
					maxScale = 3.0f - ( animation->moveSpeed - 20 ) / 130.0f;
					if ( maxScale < lf->animSpeedScale ) {
						lf->animSpeedScale = maxScale;
					}
				}
			} else if ( lf->animSpeedScale > 4.0f ) {
				lf->animSpeedScale = 4.0f;
			}
		}

		if ( bg_debugAnim.integer == 2 ) {
			Com_Printf( "MoveSpeed: %s, %i, %4.4f : %1.4f\n",
						bgs.animScriptData.animations[newAnimation & ~ANIM_TOGGLEBIT].name,
						bgs.animScriptData.animations[newAnimation & ~ANIM_TOGGLEBIT].moveSpeed,
						speed, lf->animSpeedScale );
		}
	}

	if ( lf->animationNumber ) {
		sa.index = lf->animationNumber & ~ANIM_TOGGLEBIT;
		trap_XAnimSetAnimRate( tree, BG_ANIM_HANDLE( sa ),
							   lf->animSpeedScale );
	}
}

/*
==================
BG_PlayerAnimation_VerifyAnim

  The anim tree drops an animation once its goal weight has run out, forget it
  so it gets restarted.
==================
*/
void BG_PlayerAnimation_VerifyAnim( lerpFrame_t *lf, XAnimTree *tree ) {
	scr_anim_t sa;

	sa.tree = (unsigned short)Scr_GetAnimsIndex( bgs.animScriptData.animTree );

	if ( lf->animationNumber ) {
		sa.index = lf->animationNumber & ~ANIM_TOGGLEBIT;
		if ( trap_XAnimGetWeight( tree, sa ) == 0.0f ) {
			lf->animationNumber = 0;
			lf->animation = NULL;
			lf->animationTime = 150;
		}
	}
}

/*
==================
BG_SwingAngles
==================
*/
void BG_SwingAngles( float destination, float swingTolerance, float clampTolerance,
					 float speed, float *angle, qboolean *swinging ) {
	float swing;
	float move;
	float scale;

	if ( !*swinging ) {
		// see if a swing should be started
		swing = AngleSubtract( *angle, destination );
		if ( swing > swingTolerance || swing < -swingTolerance ) {
			*swinging = qtrue;
		}
	}

	if ( !*swinging ) {
		return;
	}

	// modify the speed depending on the delta
	// so it doesn't seem so linear
	swing = AngleSubtract( destination, *angle );
	scale = fabs( swing );
	scale *= 0.05f;
	if ( scale < 0.5f ) {
		scale = 0.5f;
	}

	// swing towards the destination angle
	if ( swing >= 0 ) {
		move = bg.frametime * scale * speed;
		if ( move >= swing ) {
			move = swing;
			*swinging = qfalse;
		} else {
			*swinging = qtrue;
		}
		*angle = AngleNormalize360( *angle + move );
	} else {
		move = -( bg.frametime * scale * speed );
		if ( move <= swing ) {
			move = swing;
			*swinging = qfalse;
		} else {
			*swinging = qtrue;
		}
		*angle = AngleNormalize360( *angle + move );
	}

	// clamp to no more than tolerance
	swing = AngleSubtract( destination, *angle );
	if ( swing > clampTolerance ) {
		*angle = AngleNormalize360( destination - clampTolerance );
	} else if ( swing < -clampTolerance ) {
		*angle = AngleNormalize360( destination + clampTolerance );
	}
}

/*
==================
BG_PlayerAngles

  Swings the legs and torso towards the view, the legs turned by the direction
  of movement.
==================
*/
void BG_PlayerAngles( clientInfo_t *ci, entityState_t *es ) {
	vec3_t torsoAngles;
	vec3_t headAngles;
	float lean;
	float legsYaw;
	float dest;
	float clampTolerance;
	animation_t *animation;

	lean = ci->lerpMoveDir;
	headAngles[PITCH] = ci->playerAngles[0];
	headAngles[YAW] = ci->playerAngles[1];
	headAngles[YAW] = AngleMod( headAngles[YAW] );

	if ( es->eFlags & EF_TURRET_ACTIVE ) {
		// always center
		ci->legs.yawing = qtrue;
		ci->torso.yawing = qtrue;
		ci->torso.pitching = qtrue;
	} else if ( BG_GetConditionValue( ci, ANIM_COND_MOVETYPE, qfalse ) & ANIM_MT_CLIMBING_MASK ) {
		ci->legs.yawing = qtrue;
		ci->torso.yawing = qtrue;
		ci->torso.pitching = qtrue;
	} else if ( !( BG_GetConditionValue( ci, ANIM_COND_MOVETYPE, qfalse ) & ( ( 1 << ANIM_MT_IDLE ) | ( 1 << ANIM_MT_IDLECR ) ) ) ) {
		ci->legs.yawing = qtrue;
		ci->torso.yawing = qtrue;
		ci->torso.pitching = qtrue;
	} else if ( BG_GetConditionValue( ci, ANIM_COND_FIRING, qtrue ) ) {
		ci->torso.yawing = qtrue;
		ci->torso.pitching = qtrue;
	}

	// --------- yaw -------------
	legsYaw = headAngles[YAW] + lean;

	if ( es->eFlags & EF_DEAD ) {
		torsoAngles[YAW] = headAngles[YAW];
		legsYaw = headAngles[YAW];
		clampTolerance = 90;
	} else if ( BG_GetConditionValue( ci, ANIM_COND_MOVETYPE, qfalse ) & ANIM_MT_CLIMBING_MASK ) {
		torsoAngles[YAW] = legsYaw;
		clampTolerance = 0;
	} else if ( es->eFlags & EF_PRONE ) {
		torsoAngles[YAW] = headAngles[YAW];
		clampTolerance = 90;
	} else if ( !( es->eFlags & EF_FIRING ) ) {
		if ( es->eFlags & EF_AIMING_DOWN_SIGHT ) {
			torsoAngles[YAW] = headAngles[YAW];
		} else {
			torsoAngles[YAW] = lean * 0.3f + headAngles[YAW];
		}
		clampTolerance = 90;
	} else {
		clampTolerance = 45;
		torsoAngles[YAW] = headAngles[YAW];
	}
	BG_SwingAngles( torsoAngles[YAW], 0, clampTolerance, bg_swingSpeed.value,
					&ci->torso.yawAngle, &ci->torso.yawing );

	if ( es->eFlags & EF_DEAD ) {
		BG_SwingAngles( legsYaw, 0, 150, bg_swingSpeed.value,
						&ci->legs.yawAngle, &ci->legs.yawing );
	} else if ( es->eFlags & EF_PRONE ) {
		// prone legs are pinned; the body already points where it lies
		ci->legs.yawing = qfalse;
		ci->legs.yawAngle = headAngles[YAW] + lean;
	} else {
		animation = &bgs.animScriptData.animations[es->legsAnim & ~ANIM_TOGGLEBIT];
		if ( animation->flags & ( ANIMFL_STRAFELEFT | ANIMFL_STRAFERIGHT ) ) {
			// a strafe animation already carries the offset in the model
			ci->legs.yawing = qfalse;
			BG_SwingAngles( headAngles[YAW], 0, 150, bg_swingSpeed.value,
							&ci->legs.yawAngle, &ci->legs.yawing );
		} else if ( ci->legs.yawing ) {
			BG_SwingAngles( legsYaw, 0, 150, bg_swingSpeed.value,
							&ci->legs.yawAngle, &ci->legs.yawing );
		} else {
			BG_SwingAngles( legsYaw, 40, 150, bg_swingSpeed.value,
							&ci->legs.yawAngle, &ci->legs.yawing );
		}
	}

	if ( es->eFlags & EF_TURRET_ACTIVE ) {
		ci->torso.yawAngle = headAngles[YAW];
		ci->legs.yawAngle = headAngles[YAW];
	} else if ( BG_GetConditionValue( ci, ANIM_COND_MOVETYPE, qfalse ) & ANIM_MT_CLIMBING_MASK ) {
		ci->torso.yawAngle = headAngles[YAW] + lean;
		ci->legs.yawAngle = headAngles[YAW] + lean;
	}

	// --------- pitch -------------
	if ( es->eFlags & EF_DEAD ) {
		dest = 0;
	} else if ( es->eFlags & EF_TURRET_ACTIVE ) {
		dest = 0;
	} else if ( BG_GetConditionValue( ci, ANIM_COND_MOVETYPE, qfalse ) & ANIM_MT_CLIMBING_MASK ) {
		dest = 0;
	} else if ( headAngles[PITCH] > 180 ) {
		// only show a fraction of the pitch angle in the torso
		dest = ( headAngles[PITCH] - 360 ) * 0.6f;
	} else {
		dest = headAngles[PITCH] * 0.6f;
	}
	BG_SwingAngles( dest, 0, 45, 0.15f, &ci->torso.pitchAngle, &ci->torso.pitching );
}

/*
=================
BG_AnimPlayerConditions

  Sets the conditions known from the entity state, and the movetype and strafing
  from the animation it plays.
=================
*/
void BG_AnimPlayerConditions( entityState_t *es, clientInfo_t *ci ) {
	int legsAnim;

	BG_UpdateConditionValue( es->clientNum, ANIM_COND_WEAPONS, es->weapon, qtrue );

	BG_UpdateConditionValue( es->clientNum, ANIM_COND_WEAPONCLASS,
							 BG_GetInfoForWeapon( es->weapon )->weaponClass, qtrue );

	if ( es->eFlags & EF_AIMING_DOWN_SIGHT ) {
		BG_UpdateConditionValue( es->clientNum, ANIM_COND_WEAPON_POSITION, WEAPON_POSITION_ADS, qtrue );
	} else {
		BG_UpdateConditionValue( es->clientNum, ANIM_COND_WEAPON_POSITION, WEAPON_POSITION_HIP, qtrue );
	}

	if ( es->eFlags & EF_TURRET_ACTIVE ) {
		BG_UpdateConditionValue( es->clientNum, ANIM_COND_MOUNTED, MOUNTED_MG42, qtrue );
	} else {
		BG_UpdateConditionValue( es->clientNum, ANIM_COND_MOUNTED, MOUNTED_UNUSED, qtrue );
	}

	BG_UpdateConditionValue( es->clientNum, ANIM_COND_UNDERHAND, ci->playerAngles[0] > 0, qtrue );

	if ( es->eFlags & EF_CROUCHING ) {
		BG_UpdateConditionValue( es->clientNum, ANIM_COND_CROUCHING, qtrue, qtrue );
	} else {
		BG_UpdateConditionValue( es->clientNum, ANIM_COND_CROUCHING, qfalse, qtrue );
	}

	if ( es->eFlags & EF_FIRING ) {
		BG_UpdateConditionValue( es->clientNum, ANIM_COND_FIRING, qtrue, qtrue );
	} else {
		BG_UpdateConditionValue( es->clientNum, ANIM_COND_FIRING, qfalse, qtrue );
	}

	// reverse engineer the movetype and the strafe direction out of the
	// animation BG_ParseCommands tagged them onto
	legsAnim = es->legsAnim & ~ANIM_TOGGLEBIT;

	if ( bgs.animScriptData.animations[legsAnim].movetype ) {
		BG_UpdateConditionValue( es->clientNum, ANIM_COND_MOVETYPE,
								 bgs.animScriptData.animations[legsAnim].movetype, qfalse );
	}

	if ( bgs.animScriptData.animations[legsAnim].flags & ANIMFL_STRAFELEFT ) {
		BG_UpdateConditionValue( es->clientNum, ANIM_COND_STRAFING, STRAFING_LEFT, qtrue );
	} else if ( bgs.animScriptData.animations[legsAnim].flags & ANIMFL_STRAFERIGHT ) {
		BG_UpdateConditionValue( es->clientNum, ANIM_COND_STRAFING, STRAFING_RIGHT, qtrue );
	} else {
		BG_UpdateConditionValue( es->clientNum, ANIM_COND_STRAFING, STRAFING_NOT, qtrue );
	}
}

#ifdef CGAMEDLL
/*
==================
trap_DObjExists

  cgame is handed the DObj, NULL if there is none.
==================
*/
static qboolean trap_DObjExists( struct DObj_s *obj ) {
	return obj != 0;
}
#endif

/*
==================
BG_GetSurfIndex

  Only the client has render models.
==================
*/
short BG_GetSurfIndex( const char *name ) {
#ifdef CGAMEDLL
	return trap_R_RegisterModel( name, 7 );
#else
	return 0;
#endif
}

/*
==================
BG_GetXModel
==================
*/
void *BG_GetXModel( const char *name ) {
#ifdef CGAMEDLL
	return trap_R_GetXModelByHandle( trap_R_RegisterModel( name, 7 ) );
#else
	return trap_XModelGet( name );
#endif
}

/*
==================
BG_DObjCreate
==================
*/
void BG_DObjCreate( DObjModel *models, unsigned short numModels, XAnimTree *tree, int handle ) {
#ifdef CGAMEDLL
	trap_DObjCreate( models, numModels, tree, handle );
#else
	trap_DObjCreate( models, numModels, tree, handle, 0 );
#endif
}

static const float bg_controllerLeanDegrees = 50.0f;

#pragma optimize("p",on)
/*
==================
BG_Player_DoControllersInternal

  Works out the goal angles of every bone controller and the tag_origin
  offset for this frame.
==================
*/
void BG_Player_DoControllersInternal( BG_DOBJ_PARM, const entityState_t *es, int *partBits,
									  clientInfo_t *ci, clientControllers_t *control ) {
	vec3_t torsoAngles;
	vec3_t headAngles;
	vec3_t angles;
	vec3_t origin;
	vec3_t controllerAngles[6];	// back_low, back_mid, back_up, neck, head, pelvis
	int i;
	float lean;
	float leanAngle;
	float s, c;
#ifdef CGAMEDLL
	int debugClientNum;
#endif

	if ( es->eFlags & EF_TURRET_ACTIVE ) {
		memset( control, 0, sizeof( *control ) );
		return;
	}

#ifdef CGAMEDLL
	debugClientNum = es->clientNum;
#endif
	VectorClear( angles );
	VectorClear( torsoAngles );
	headAngles[0] = ci->playerAngles[0];
	headAngles[1] = ci->playerAngles[1];
	angles[1] = ci->legs.yawAngle;
	torsoAngles[1] = ci->torso.yawAngle;

	if ( !( ci->clientConditions[ANIM_COND_MOVETYPE][0] & ANIM_MT_CLIMBING_MASK ) ) {
		torsoAngles[0] = ci->torso.pitchAngle;
		if ( es->eFlags & EF_PRONE ) {
			torsoAngles[0] = AngleNormalize180( torsoAngles[0] );
			if ( torsoAngles[0] > 0 ) {
				torsoAngles[0] *= 0.5f;
			} else {
				torsoAngles[0] *= 0.25f;
			}
		}
	}

	headAngles[0] = AngleSubtract( headAngles[0], torsoAngles[0] );
	headAngles[1] = AngleSubtract( headAngles[1], torsoAngles[1] );
	torsoAngles[0] = AngleSubtract( torsoAngles[0], angles[0] );
	torsoAngles[1] = AngleSubtract( torsoAngles[1], angles[1] );

	VectorSet( origin, 0, 0, es->fTorsoHeight );

	lean = GetLeanFraction( ci->lerpLean );
	leanAngle = bg_controllerLeanDegrees * lean;
	torsoAngles[2] = leanAngle * 0.925f;
	headAngles[2] = leanAngle * 0.925f;
	origin[1] = lean * -2.5f;

	if ( !( es->eFlags & EF_DEAD ) ) {
		angles[1] = AngleSubtract( angles[1], ci->playerAngles[1] );
	}

	if ( es->eFlags & EF_PRONE ) {
		if ( lean != 0 ) {
			headAngles[2] *= 0.5f;
		}
		angles[0] = es->fTorsoPitch;

		// swing the hips out to the side the torso turns to
		SinCos( DEG2RAD( torsoAngles[1] ), &s, &c );
		origin[0] = ( 1.0f - c ) * -24.0f;
		origin[1] -= s * 12.0f;
		if ( s * lean > 0 ) {
			origin[1] -= ( 1.0f - c ) * lean * 16.0f;
		}

		controllerAngles[0][0] = 0;
		controllerAngles[0][1] = torsoAngles[2] * -1.2f;
		controllerAngles[0][2] = torsoAngles[2] * 0.3f;
#ifdef CGAMEDLL
		if ( cg_debugProneCheck.integer == 4 ) {
			controllerAngles[0][0] = BG_DEBUG_PRONE_SIN() * 45.0f;
		} else if ( cg_debugProneCheck.integer == 6 ) {
			controllerAngles[0][0] = BG_DEBUG_PRONE_SIN() * -45.0f;
		} else
#endif
		if ( es->fTorsoPitch != 0 || es->fWaistPitch != 0 ) {
			controllerAngles[0][0] = AngleSubtract( es->fTorsoPitch, es->fWaistPitch );
		}

		controllerAngles[1][0] = 0;
		controllerAngles[1][2] = torsoAngles[2] * 0.2f;
		controllerAngles[1][1] = torsoAngles[1] * 0.1f - torsoAngles[2] * 0.2f;

		controllerAngles[2][0] = torsoAngles[0];
		controllerAngles[2][1] = torsoAngles[1] * 0.8f - torsoAngles[2] * -1.0f;
		controllerAngles[2][2] = torsoAngles[2] * -0.2f;
	} else {
		if ( lean != 0 ) {
			if ( es->eFlags & EF_CROUCHING ) {
				if ( lean > 0 ) {
					torsoAngles[2] *= 1.5f;
					headAngles[2] *= 1.5f;
				} else {
					torsoAngles[2] *= 1.25f;
					headAngles[2] *= 1.25f;
				}
			} else {
				if ( lean > 0 ) {
					torsoAngles[2] *= 0.8f;
					headAngles[2] *= 0.8f;
				} else {
					torsoAngles[2] *= 1.25f;
					headAngles[2] *= 1.25f;
				}
			}
		}

		angles[2] = leanAngle * 0.075f;

		controllerAngles[0][0] = torsoAngles[0] * 0.2f;
		controllerAngles[0][1] = torsoAngles[1] * 0.4f;
		controllerAngles[0][2] = torsoAngles[2] * 0.5f;
#ifdef CGAMEDLL
		if ( cg_debugProneCheck.integer == 4 ) {
			controllerAngles[0][0] += BG_DEBUG_PRONE_SIN() * 45.0f;
		} else if ( cg_debugProneCheck.integer == 6 ) {
			controllerAngles[0][0] -= BG_DEBUG_PRONE_SIN() * 45.0f;
		} else
#endif
		if ( es->fTorsoPitch != 0 || es->fWaistPitch != 0 ) {
			controllerAngles[0][0] += AngleSubtract( es->fTorsoPitch, es->fWaistPitch );
		}

		controllerAngles[1][0] = torsoAngles[0] * 0.3f;
		controllerAngles[1][1] = torsoAngles[1] * 0.4f;
		controllerAngles[1][2] = torsoAngles[2] * 0.5f;

		controllerAngles[2][0] = torsoAngles[0] * 0.5f;
		controllerAngles[2][1] = torsoAngles[1] * 0.2f;
		controllerAngles[2][2] = torsoAngles[2] * -0.6f;
	}

	controllerAngles[3][0] = headAngles[0] * 0.3f;
	controllerAngles[3][1] = headAngles[1] * 0.3f;
	controllerAngles[3][2] = 0;

	controllerAngles[4][0] = headAngles[0] * 0.7f;
	controllerAngles[4][1] = headAngles[1] * 0.7f;
	controllerAngles[4][2] = headAngles[2] * -0.3f;

	VectorClear( controllerAngles[5] );
#ifdef CGAMEDLL
	if ( cg_debugProneCheck.integer == 5 ) {
		controllerAngles[5][0] = BG_DEBUG_PRONE_SIN() * 45.0f;
	} else if ( cg_debugProneCheck.integer == 6 ) {
		controllerAngles[5][0] = BG_DEBUG_PRONE_SIN() * 45.0f;
	} else
#endif
	if ( es->fWaistPitch != 0 || es->fTorsoPitch != 0 ) {
		controllerAngles[5][0] = AngleSubtract( es->fWaistPitch, es->fTorsoPitch );
	}

	for ( i = 0; i < 6; i++ ) {
		VectorCopy( controllerAngles[i], control->angles[i] );
	}
	VectorCopy( angles, control->tag_origin_angles );
	VectorCopy( origin, control->tag_origin_offset );
}
#pragma optimize("p",off)

/*
==================
BG_LerpAngles

  Moves each angle towards its goal by at most maxAngleChange.
==================
*/
void BG_LerpAngles( vec3_t angles_goal, float maxAngleChange, vec3_t angles ) {
	float diff;
	int i;

	for ( i = 0; i < 3; i++ ) {
		diff = angles_goal[i] - angles[i];
		if ( diff > maxAngleChange ) {
			angles[i] += maxAngleChange;
		} else if ( diff < -maxAngleChange ) {
			angles[i] -= maxAngleChange;
		} else {
			angles[i] = angles_goal[i];
		}
	}
}

/*
==================
BG_LerpOffset

  Moves the offset towards its goal by at most maxOffsetChange units.
==================
*/
void BG_LerpOffset( vec3_t offset_goal, float maxOffsetChange, vec3_t offset ) {
	vec3_t diff;
	float lengthSq;
	float scale;

	VectorSubtract( offset_goal, offset, diff );
	lengthSq = DotProduct( diff, diff );
	if ( lengthSq == 0 ) {
		return;
	}

	scale = maxOffsetChange * __fsqrt( lengthSq );
	if ( scale < 1.0f ) {
		VectorMA( offset, scale, diff, offset );
	} else {
		VectorCopy( offset_goal, offset );
	}
}

/*
==================
BG_Player_DoControllers

  Bends the spine, neck, head and pelvis so the model looks where the player
  looks and leans where the player leans.  The controllers ease towards the
  goal pose instead of snapping to it.
==================
*/
void BG_Player_DoControllers( BG_DOBJ_PARM, const entityState_t *es, int *partBits, clientInfo_t *ci ) {
	clientControllers_t control;
	float maxAngleChange;
	int i;

	BG_Player_DoControllersInternal( BG_DOBJ, es, partBits, ci, &control );

	maxAngleChange = bg.frametime * 0.18f;
	for ( i = 0; i < 6; i++ ) {
		BG_LerpAngles( control.angles[i], maxAngleChange, ci->control.angles[i] );
		BG_DObjSetControlTagAngles( BG_DOBJ, partBits, controller_names[i], ci->control.angles[i] );
	}

	BG_LerpAngles( control.tag_origin_angles, maxAngleChange, ci->control.tag_origin_angles );
	BG_LerpOffset( control.tag_origin_offset, bg.frametime * 0.1f, ci->control.tag_origin_offset );
	BG_DObjSetLocalTag( BG_DOBJ, partBits, "tag_origin", ci->control.tag_origin_offset,
						ci->control.tag_origin_angles );
}


/*
==================
BG_PlayerAnimation
==================
*/
void BG_PlayerAnimation( BG_DOBJ_PARM, entityState_t *es, clientInfo_t *ci ) {
	XAnimTree *tree;

	BG_PlayerAngles( ci, es );
	BG_AnimPlayerConditions( es, ci );

	tree = ci->pXAnimTree;
	BG_PlayerAnimation_VerifyAnim( &ci->legs, tree );
	BG_PlayerAnimation_VerifyAnim( &ci->torso, tree );

	if ( ci->leftHandGun && !( ci->torso.animationNumber & ~ANIM_TOGGLEBIT ) ) {
		// no torso animation to hold the gun in the left hand any more
		ci->leftHandGun = 0;
		ci->dobjDirty = 1;
	}

	BG_RunLerpFrameRate( ci, &ci->legs, es, es->legsAnim );
	BG_RunLerpFrameRate( ci, &ci->torso, es, es->torsoAnim );
}

/*
==================
BG_UpdatePlayerDObj

  Rebuilds the player's DObj out of his model and attachments, but only when the
  weapon changed or the torso animation asked for it.
==================
*/
void BG_UpdatePlayerDObj( BG_DOBJ_PARM, entityState_t *es, clientInfo_t *ci ) {
	DObjModel models[MAX_ATTACHED_MODELS + 2];  // body, attachments, the client's weapon
	XAnimTree *tree;
	qboolean dobjExists;
	int weapon;
#ifdef CGAMEDLL
	weaponInfo_t *weaponInfo;
#endif
	int modelCount;
	int i;

	dobjExists = trap_DObjExists( BG_DOBJ );

	weapon = es->weapon;
	if ( es->eFlags & EF_TURRET_ACTIVE ) {
		// on a turret the player holds nothing
		weapon = 0;
	}

	if ( !ci->infoValid || !ci->model[0] ) {
		trap_SafeDObjFree( es->number, qtrue );
		return;
	}

	if ( dobjExists ) {
		if ( ci->iDObjWeapon == weapon && !ci->dobjDirty ) {
			return;
		}
		trap_SafeDObjFree( es->number, qfalse );
	}

	tree = ci->pXAnimTree;

#ifdef CGAMEDLL
	models[0].negativeModelIndex = trap_R_RegisterModel( ci->model, 7 );
	if ( !models[0].negativeModelIndex ) {
		Com_Error( ERR_DROP, "\x15" "Could not load model '%s'", ci->model );
	}
#else
	models[0].negativeModelIndex = 0;
#endif
	models[0].model = BG_GetXModel( ci->model );
	models[0].tagName = NULL;
	models[0].ignoreCollision = qfalse;
	modelCount = 1;

	for ( i = 0 ; i < MAX_ATTACHED_MODELS ; i++ ) {
		if ( !ci->attachModelNames[i][0] ) {
			continue;
		}
#ifdef CGAMEDLL
		models[modelCount].negativeModelIndex = trap_R_RegisterModel( ci->attachModelNames[i], 7 );
		if ( !models[modelCount].negativeModelIndex ) {
			Com_Error( ERR_DROP, "\x15" "Could not load model '%s'", ci->attachModelNames[i] );
		}
#else
		models[modelCount].negativeModelIndex = 0;
#endif
		models[modelCount].model = BG_GetXModel( ci->attachModelNames[i] );
		models[modelCount].tagName = ci->attachTagNames[i];
#ifdef CGAMEDLL
		models[modelCount].ignoreCollision = qfalse;
#else
		models[modelCount].ignoreCollision = ( ent->attachIgnoreCollision & ( 1 << i ) ) != 0;
#endif
		modelCount++;
	}

#ifdef CGAMEDLL
	// the held weapon's world model rides on the hand tag
	if ( weapon ) {
		weaponInfo = &cg_weapons[weapon];
		if ( weaponInfo->worldModel ) {
			models[modelCount].model = trap_R_GetXModelByHandle( weaponInfo->worldModel );
			models[modelCount].negativeModelIndex = (short)weaponInfo->worldModel;
			models[modelCount].tagName = ci->leftHandGun ? "tag_weapon_left" : "tag_weapon_right";
			models[modelCount].ignoreCollision = qfalse;
			modelCount++;
		}
	}
#endif

	BG_DObjCreate( models, modelCount, tree, es->number );

	ci->iDObjWeapon = weapon;
	ci->dobjDirty = 0;
}

/*
==================
BG_FindAnims
==================
*/
void BG_FindAnims( void ) {
	Scr_FindAnim( "multiplayer", "root", &bgs.rootAnim );
	Scr_FindAnim( "multiplayer", "torso", &bgs.torsoAnim );
	Scr_FindAnim( "multiplayer", "legs", &bgs.legsAnim );
	Scr_FindAnim( "multiplayer", "turning", &bgs.turningAnim );
}

/*
==================
BG_FindAnimTree
==================
*/
XAnim *BG_FindAnimTree( const char *treeName, qboolean errorIfMissing ) {
	XAnim *tree;

	tree = Scr_FindAnimTree( treeName );
	if ( !tree && errorIfMissing ) {
		Com_Error( ERR_DROP, "\x15" "Could not find animation tree '%s'", treeName );
	}

	return tree;
}

/*
==================
BG_FindAnimTrees

  Sets the player anim tree and the torso, legs and turning anims the animation
  script blends between.
==================
*/
void BG_FindAnimTrees( void ) {
	XAnim *tree;

	tree = BG_FindAnimTree( "multiplayer", qtrue );

	bgs.animTree = tree;
	bgs.animScriptData.animTree = tree;

	bgs.animScriptData.torsoAnim = bgs.torsoAnim;
	bgs.animScriptData.legsAnim = bgs.legsAnim;
	bgs.animScriptData.turningAnim = bgs.turningAnim;
}

/*
==================
BG_LoadAnimTreeInstances

  Creates every client's anim tree instance, and in cgame every corpse's.
==================
*/
void BG_LoadAnimTreeInstances( void ) {
	XAnim *tree;
	int i;

	tree = bgs.animTree;

	for ( i = 0; i < MAX_CLIENTS; i++ ) {
		bgs.clientinfo[i].pXAnimTree = trap_XAnimCreateTree( tree );
	}
#ifdef CGAMEDLL
	for ( i = 0; i < MAX_CORPSES; i++ ) {
		cgs.corpseinfo[i].pXAnimTree = trap_XAnimCreateTree( tree );
	}
#endif
}
