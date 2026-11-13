#include "../qcommon/qcommon.h"

#include "tr_local.h"

/* the shader is parsed into these global variables, then copied into
 * dynamically allocated memory if it is valid. */
static texModInfo_t  texMods[MAX_SHADER_STAGES][NUM_TEXTURE_BUNDLES][TR_MAX_TEXMODS];
static shader_t      shader;
static unsigned char g_bStageRequires[0x10];
static shaderStage_t stages[MAX_SHADER_STAGES];

typedef struct shaderStringPointer_s {
	char *pStr;
	struct shaderStringPointer_s *next;
} shaderStringPointer_t;
shaderStringPointer_t shaderChecksumLookup[4096];
char *s_shaderText;


const char *skySuffix[6] = { "rt", "bk", "lf", "ft", "up", "dn" };

static shader_t *hashTable[4096];


typedef struct {
	const char  *token;
	unsigned int glRegister;
	unsigned int componentUsage;
} tr_nvRegisterDef_t;

typedef struct {
	int blendA;
	int blendB;
	int multitextureEnv;
	int multitextureBlend;
} collapse_t;
#ifndef SINGLEPLAYER
int IsPowerOfTwo( int x ) {
	return ( x & ( x - 1 ) ) == 0;
}
#endif

static int generateHashValue( char *fname ) {
	int   hash;
	int   i;
	int   letter;

	hash = 0;
	i = 0;
	while ( fname[i] != '\0' ) {
		letter = tolower( fname[i] );
		if ( letter == '.' )        /* don't include extension */
			break;
		if ( letter == '\\' )       /* damn path names */
			letter = '/';
		hash += letter * ( i + 119 );
		i++;
	}
	return hash & 0xFFF;
}

int MergableShader( shader_t *shader ) {
	image_t *collected[256];
	int count;
	int i;
	unsigned int j;
	textureBundle_t *bundle;
	image_t *image;
	shaderStage_t *stage;

	shader->mergeImage = 0;
	if ( shader->flags & ( SHADER_DEFAULTED | SHADER_SKY ) )
		return 0;
	shader->flags |= SHADER_DELAYED_IMAGES;
	count = 0;
	for ( i = 0; i < shader->numUnfoggedPasses; i++ ) {
		stage = shader->stages[i];
		if ( stage->vertexProgram ) {
			shader->mergeImage = 0;
			return 0;
		}
		for ( j = 0, bundle = stage->bundle; j < 8; j++, bundle++ ) {
			image = bundle->image[0];
			if ( !image )
				break;
			if ( bundle->tcGen != TCGEN_TEXTURE )
				collected[count++] = image;
			else if ( image != tr.whiteImage || bundle->numImageAnimations > 1 ) {
				if ( shader->mergeImage && shader->mergeImage != image ) {
					shader->mergeImage = 0;
					return 0;
				}
				if ( bundle->numTexMods || bundle->numImageAnimations > 1 || bundle->nvTextureShader )
					return 0;
				shader->mergeImage = image;
			}
		}
	}
	if ( !shader->mergeImage )
		return 0;
	for ( i = 0; i < count; i++ ) {
		if ( collected[i] == shader->mergeImage ) {
			shader->mergeImage = 0;
			return 0;
		}
	}
	return 1;
}

void UpdateDelayLoadImagesForShader( shader_t *shader, int forceLoad ) {
	unsigned int    flags;
	textureBundle_t *bundle;
	int             imageIndex;
	image_t        *image;
	shaderStage_t **stagePtr;
	unsigned int    bundleIndex;
	int             stageIndex;

	flags = shader->flags;
	if ( ( flags & SHADER_DELAYED_IMAGES ) != 0 ) {
		if ( !tr.delayedImageGroup || tr.delayedImageGroupTileMode >= r_optimizeTextures->integer )
			forceLoad = 1;
		shader->flags = flags & ~SHADER_DELAYED_IMAGES;

		stageIndex = 0;
		if ( shader->numUnfoggedPasses > 0 ) {
			stagePtr = shader->stages;
			do {
				bundleIndex = 0;
				bundle = ( *stagePtr )->bundle;
				do {
					if ( !bundle->image[0] )
						break;
					imageIndex = 0;
					do {
						image = bundle->image[imageIndex];
						R_UpdateDelayLoadImage( image, shader, forceLoad );
						if ( image->flags & IMAGE_FLAG_DELAYED_UPLOAD )
							shader->flags |= SHADER_DELAYED_IMAGES;
						++imageIndex;
					} while ( imageIndex < bundle->numImageAnimations );
					++bundleIndex;
					bundle++;
				} while ( bundleIndex < 8 );
				++stageIndex;
				++stagePtr;
			} while ( stageIndex < shader->numUnfoggedPasses );
		}
	}
	return;
}

int CompareTexEnvCombineArgs( const texEnvEquation_t *argsA, const texEnvEquation_t *argsB ) {
	int result;

	result = argsA->function - argsB->function;
	if ( result )
		return result;
	result = argsA->source[0] - argsB->source[0];
	if ( result )
		return result;
	result = argsA->source[1] - argsB->source[1];
	if ( result )
		return result;
	result = argsA->source[2] - argsB->source[2];
	if ( result )
		return result;
	result = argsA->operand[0] - argsB->operand[0];
	if ( result )
		return result;
	result = argsA->operand[1] - argsB->operand[1];
	if ( result )
		return result;
	result = argsA->operand[2] - argsB->operand[2];
	if ( result )
		return result;
	if ( argsA->scale != argsB->scale )
		return ( argsA->scale < argsB->scale ) ? -1 : 1;
	return 0;
}

int CompareTexEnvCombine( const texEnvCombine_t *combineA, const texEnvCombine_t *combineB ) {
	int result;

	result = combineA - combineB;
	if ( !result && combineA ) {
		result = CompareTexEnvCombineArgs( &combineA->rgb, &combineB->rgb );
		if ( result )
			return result;
		result = CompareTexEnvCombineArgs( &combineA->alpha, &combineB->alpha );
		if ( result )
			return result;
		if ( combineA->color[0] != combineB->color[0] )
			return ( combineA->color[0] < combineB->color[0] ) ? -1 : 1;
		if ( combineA->color[1] != combineB->color[1] )
			return ( combineA->color[1] < combineB->color[1] ) ? -1 : 1;
		if ( combineA->color[2] != combineB->color[2] )
			return ( combineA->color[2] < combineB->color[2] ) ? -1 : 1;
		if ( combineA->color[3] != combineB->color[3] )
			return ( combineA->color[3] < combineB->color[3] ) ? -1 : 1;
		return 0;
	}
	return result;
}

int CompareNvTexShaders( const nvTextureShader_t *texShaderA, const nvTextureShader_t *texShaderB ) {
	int result;

	result = texShaderA - texShaderB;
	if ( !result && texShaderA ) {
		result = texShaderA->operation - texShaderB->operation;
		if ( result )
			return result;
		result = texShaderA->textureSource - texShaderB->textureSource;
		if ( result )
			return result;
		result = texShaderA->inputMapping - texShaderB->inputMapping;
		if ( result )
			return result;
		result = texShaderA->argument.cull[0] - texShaderB->argument.cull[0];
		if ( result )
			return result;
		result = texShaderA->argument.cull[1] - texShaderB->argument.cull[1];
		if ( result )
			return result;
		result = texShaderA->argument.cull[2] - texShaderB->argument.cull[2];
		if ( result )
			return result;
		return texShaderA->argument.cull[3] - texShaderB->argument.cull[3];
	}
	return result;
}

int CompareNvRegisterCombiners( const ShaderNVCombinerState *combinersA, const ShaderNVCombinerState *combinersB ) {
	int result;

	result = combinersA - combinersB;
	if ( !result && combinersA )
		result = memcmp( combinersA, combinersB, sizeof( *combinersA ) );
	return result;
}

int CompareWaveForms( const waveForm_t *waveA, const waveForm_t *waveB ) {
	if ( waveA->func != waveB->func )
		return waveA->func - waveB->func;
	if ( waveA->base != waveB->base )
		return ( waveA->base < waveB->base ) ? -1 : 1;
	if ( waveA->amplitude != waveB->amplitude )
		return ( waveA->amplitude < waveB->amplitude ) ? -1 : 1;
	if ( waveA->phase != waveB->phase )
		return ( waveA->phase < waveB->phase ) ? -1 : 1;
	if ( waveA->frequency != waveB->frequency )
		return ( waveA->frequency < waveB->frequency ) ? -1 : 1;
	return 0;
}

int CompareTextureBundles( const textureBundle_t *bundleA, const textureBundle_t *bundleB, const image_t *mergeImageA, const image_t *mergeImageB ) {
	int result;
	int type;
	int i;

	result = bundleA->image[0] - bundleB->image[0];
	/* comparable only when both bundles have the same image, or the two images
	 * being merged */
	if ( !( ( !result || ( bundleA->image[0] == mergeImageA && bundleB->image[0] == mergeImageB ) )
	        && bundleA->image[0] != 0 && bundleB->image[0] != 0 ) )
		return result;

	if ( bundleA->numImageAnimations > 1 || bundleB->numImageAnimations > 1 ) {
		result = bundleA->numImageAnimations - bundleB->numImageAnimations;
		if ( result )
			return result;
		if ( bundleA->imageAnimationSpeed != bundleB->imageAnimationSpeed )
			return ( bundleA->imageAnimationSpeed < bundleB->imageAnimationSpeed ) ? -1 : 1;
		for ( i = 1; i < bundleA->numImageAnimations; ++i ) {
			result = bundleA->image[i] - bundleB->image[1];
			if ( result )
				return result;
		}
	}

	result = bundleA->waterMap - bundleB->waterMap;
	if ( result )
		return result;
	result = bundleA->texCoordComponentCount - bundleB->texCoordComponentCount;
	if ( result )
		return result;
	result = bundleA->textureEnvMode - bundleB->textureEnvMode;
	if ( result )
		return result;
	type = bundleA->tcGen;
	result = type - bundleB->tcGen;
	if ( result )
		return result;

	if ( type != 3 ) {
		if ( type == 6 ) {
			result = memcmp( bundleA->tcGenVectors, bundleB->tcGenVectors, 24 );
			if ( result )
				return result;
		}
		result = bundleA->numTexMods - bundleB->numTexMods;
		if ( result )
			return result;
		for ( i = 0; i < bundleA->numTexMods; ++i ) {
			result = memcmp( &bundleA->texMods[i], &bundleB->texMods[i], 68 );
			if ( result )
				return result;
		}
		result = CompareNvTexShaders( bundleA->nvTextureShader, bundleB->nvTextureShader );
		if ( result )
			return result;
	}

	result = bundleA->videoMapHandle - bundleB->videoMapHandle;
	if ( result )
		return result;
	result = bundleA->isLightmap - bundleB->isLightmap;
	if ( result )
		return result;
	result = bundleA->isVideoMap - bundleB->isVideoMap;
	if ( result )
		return result;
	result = bundleA->oneShotAnimMap - bundleB->oneShotAnimMap;
	if ( result )
		return result;
	return CompareTexEnvCombine( bundleA->texEnvCombine, bundleB->texEnvCombine );
}

int CompareMergableShaders( const shader_t *s1, const shader_t *s2, const image_t *mergeImageA, const image_t *mergeImageB ) {
	shaderStage_t *st1;
	shaderStage_t *st2;
	int            result;
	int            numStages;
	int            stageIndex;
	int            bundleIndex;

	if ( s2 == s1 )
		return 0;
	result = s2->lightmapIndex - s1->lightmapIndex;
	if ( result )
		return result;
	result = (int)s2->flags - (int)s1->flags;
	if ( result )
		return result;
	result = (int)s2->needsFlags - (int)s1->needsFlags;
	if ( result )
		return result;
	result = (int)s2->lightingFlags - (int)s1->lightingFlags;
	if ( result )
		return result;
	if ( s2->sort != s1->sort )
		return ( s2->sort < s1->sort ) ? -1 : 1;
	result = s2->cullType - s1->cullType;
	if ( result )
		return result;
	result = s2->numUnfoggedPasses - s1->numUnfoggedPasses;
	if ( result )
		return result;

	numStages = s2->numUnfoggedPasses;
	for ( stageIndex = 0; stageIndex < numStages; ++stageIndex ) {
		st2 = s2->stages[stageIndex];
		st1 = s1->stages[stageIndex];
		result = (int)st2->flags - (int)st1->flags;
		if ( result )
			return result;

		for ( bundleIndex = 0; bundleIndex < 8; ++bundleIndex ) {
			result = CompareTextureBundles( &st2->bundle[bundleIndex], &st1->bundle[bundleIndex], mergeImageA, mergeImageB );
			if ( result )
				return result;
		}

		result = st2->atiFragmentShader - st1->atiFragmentShader;
		if ( result )
			return result;
		result = CompareNvRegisterCombiners( st2->registerCombiners, st1->registerCombiners );
		if ( result )
			return result;

		result = st2->rgbGen - st1->rgbGen;
		if ( result )
			return result;
		switch ( st2->rgbGen ) {
		case CGEN_WAVEFORM:
			result = CompareWaveForms( &st2->rgbWave, &st1->rgbWave );
			if ( result )
				return result;
			/* fall through */
		case CGEN_CONST:
			result = st2->constantColor[0] - st1->constantColor[0];
			if ( result )
				return result;
			result = st2->constantColor[1] - st1->constantColor[1];
			if ( result )
				return result;
			result = st2->constantColor[2] - st1->constantColor[2];
			if ( result )
				return result;
			break;
		}

		result = st2->alphaGen - st1->alphaGen;
		if ( result )
			return result;
		switch ( st2->alphaGen ) {
		case AGEN_WAVEFORM:
			result = CompareWaveForms( &st2->alphaWave, &st1->alphaWave );
			if ( result )
				return result;
			/* fall through */
		case AGEN_CONST:
			result = st2->constantColor[3] - st1->constantColor[3];
			if ( result )
				return result;
			break;
		}

		result = (int)st2->stateBits - (int)st1->stateBits;
		if ( result )
			return result;
	}
	return 0;
}

int MatchShaderTokenOnLine( char **data_p, const char *expect, const char *context ) {
	const char *token;

	if ( parseInfo->ungetReady ) {
		parseInfo->ungetReady = qfalse;
		if ( parseInfo->spaceDelimited == qfalse ) {
			token = parseInfo->token;               /* reuse the unget'd token */
		} else {
			*data_p = parseInfo->backup_text;
			parseInfo->lines = parseInfo->backup_lines;
			token = Com_ParseExt( data_p, qfalse );
		}
	} else {
		token = Com_ParseExt( data_p, qfalse );
	}
	if ( _stricmp( token, expect ) ) {
		ri.Printf( PRINT_WARNING, "WARNING: %s missing '%s', found '%s' instead in shader '%s'\n",
		           context, expect, token, shader.name );
		return 0;
	}
	return 1;
}

int MatchShaderToken( char **data_p, const char *expect, const char *context ) {
	char *token;

	token = Com_Parse( data_p );
	if ( _stricmp( token, expect ) ) {
		ri.Printf( PRINT_WARNING, "WARNING: %s missing '%s', found '%s' instead in shader '%s'\n",
		           context, expect, token, shader.name );
		return 0;
	}
	return 1;
}

int ParseVector( char **data_p, int count, float *out ) {
	char *token;
	int   i;


	token = Com_ParseOnLine( data_p );
	if ( strcmp( token, "(" ) ) {
		ri.Printf( PRINT_WARNING, "WARNING: missing parenthesis in shader '%s'\n", shader.name );
		return 0;
	}

	for ( i = 0; i < count; ++i ) {
		token = Com_ParseOnLine( data_p );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing vector element in shader '%s'\n", shader.name );
			return 0;
		}
		out[i] = atof( token );
	}


	token = Com_ParseOnLine( data_p );
	if ( strcmp( token, ")" ) ) {
		ri.Printf( PRINT_WARNING, "WARNING: missing parenthesis in shader '%s'\n", shader.name );
		return 0;
	}
	return 1;
}

int NameToAFunc( const char *funcname ) {
	if ( funcname ) {
		if ( !Q_stricmp( funcname, "GT0" ) )
			return GLS_ATEST_GT_0;
		if ( !Q_stricmp( funcname, "LT128" ) )
			return GLS_ATEST_LT_80;
		if ( !Q_stricmp( funcname, "GE128" ) )
			return GLS_ATEST_GE_80;
	}

	ri.Printf( PRINT_WARNING, "WARNING: invalid alphaFunc name '%s' in shader '%s'\n",
	           funcname, shader.name );
	return 0;
}

int NameToSrcBlendMode( const char *name ) {
	if ( !Q_stricmp( name, "GL_ONE" ) )
		return GLS_SRCBLEND_ONE;
	if ( !Q_stricmp( name, "GL_ZERO" ) )
		return GLS_SRCBLEND_ZERO;
	if ( !Q_stricmp( name, "GL_DST_COLOR" ) )
		return GLS_SRCBLEND_DST_COLOR;
	if ( !Q_stricmp( name, "GL_ONE_MINUS_DST_COLOR" ) )
		return GLS_SRCBLEND_ONE_MINUS_DST_COLOR;
	if ( !Q_stricmp( name, "GL_SRC_ALPHA" ) )
		return GLS_SRCBLEND_SRC_ALPHA;
	if ( !Q_stricmp( name, "GL_ONE_MINUS_SRC_ALPHA" ) )
		return GLS_SRCBLEND_ONE_MINUS_SRC_ALPHA;
	if ( !Q_stricmp( name, "GL_DST_ALPHA" ) )
		return GLS_SRCBLEND_DST_ALPHA;
	if ( !Q_stricmp( name, "GL_ONE_MINUS_DST_ALPHA" ) )
		return GLS_SRCBLEND_ONE_MINUS_DST_ALPHA;
	if ( !Q_stricmp( name, "GL_SRC_ALPHA_SATURATE" ) )
		return GLS_SRCBLEND_ALPHA_SATURATE;

	ri.Printf( PRINT_WARNING, "WARNING: unknown blend mode '%s' in shader '%s', substituting GL_ONE\n",
	           name, shader.name );
	return GLS_SRCBLEND_ONE;
}

int NameToDstBlendMode( const char *name ) {
	if ( !Q_stricmp( name, "GL_ONE" ) )
		return GLS_DSTBLEND_ONE;
	if ( !Q_stricmp( name, "GL_ZERO" ) )
		return GLS_DSTBLEND_ZERO;
	if ( !Q_stricmp( name, "GL_SRC_ALPHA" ) )
		return GLS_DSTBLEND_SRC_ALPHA;
	if ( !Q_stricmp( name, "GL_ONE_MINUS_SRC_ALPHA" ) )
		return GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA;
	if ( !Q_stricmp( name, "GL_DST_ALPHA" ) )
		return GLS_DSTBLEND_DST_ALPHA;
	if ( !Q_stricmp( name, "GL_ONE_MINUS_DST_ALPHA" ) )
		return GLS_DSTBLEND_ONE_MINUS_DST_ALPHA;
	if ( !Q_stricmp( name, "GL_SRC_COLOR" ) )
		return GLS_DSTBLEND_SRC_COLOR;
	if ( !Q_stricmp( name, "GL_ONE_MINUS_SRC_COLOR" ) )
		return GLS_DSTBLEND_ONE_MINUS_SRC_COLOR;

	ri.Printf( PRINT_WARNING, "WARNING: unknown blend mode '%s' in shader '%s', substituting GL_ONE\n",
	           name, shader.name );
	return GLS_DSTBLEND_ONE;
}

int NameToGenFunc( const char *funcname ) {
	if ( !Q_stricmp( funcname, "sin" ) )
		return 1;
	if ( !Q_stricmp( funcname, "square" ) )
		return 2;
	if ( !Q_stricmp( funcname, "triangle" ) )
		return 3;
	if ( !Q_stricmp( funcname, "sawtooth" ) )
		return 4;
	if ( !Q_stricmp( funcname, "inversesawtooth" ) )
		return 5;
	if ( !Q_stricmp( funcname, "noise" ) )
		return 6;

	ri.Printf( PRINT_WARNING, "WARNING: invalid genfunc name '%s' in shader '%s'\n",
	           funcname, shader.name );
	return 1;
}

void ParseWaveForm( char **data_p, waveForm_t *wave ) {
	char *token;

	token = Com_ParseOnLine( data_p );
	if ( !*token )
		goto missing;

	wave->func = NameToGenFunc( token );
	token = Com_ParseOnLine( data_p );
	if ( !*token )
		goto missing;
	wave->base = atof( token );
	token = Com_ParseOnLine( data_p );
	if ( !*token )
		goto missing;
	wave->amplitude = atof( token );
	token = Com_ParseOnLine( data_p );
	if ( !*token )
		goto missing;
	wave->phase = atof( token );
	token = Com_ParseOnLine( data_p );
	if ( !*token )
		goto missing;
	wave->frequency = atof( token );
	return;

missing:
	ri.Printf( PRINT_WARNING, "WARNING: missing waveform parm in shader '%s'\n", shader.name );
}

double MaxWaveFormDeformation( const waveForm_t *wave ) {
	/* max( |base - amplitude|, |amplitude + base| ) */
	return fabs( wave->base - wave->amplitude ) > fabs( wave->amplitude + wave->base )
	     ? fabs( wave->base - wave->amplitude )
	     : fabs( wave->amplitude + wave->base );
}

void ParseTexMod( int bundleIndex, shaderStage_t *stage, char *data_p ) {
	textureBundle_t *bundle;
	texModInfo_t    *tm;
	int             *numTexMods;
	image_t         *image;
	char            *token;
	char           **text = &data_p;

	bundle     = &stage->bundle[bundleIndex];
	numTexMods = &stage->bundle[bundleIndex].numTexMods;
	if ( *numTexMods == 4 ) {
		ri.Error( ERR_DROP, "\x15" "ERROR: too many tcMod stages in shader '%s'\n", shader.name );
		return;
	}
	tm    = &bundle->texMods[*numTexMods];
	token = Com_ParseOnLine( text );
	image = bundle->image[0];
	if ( !image ) {
		ri.Error( ERR_DROP, "\x15" "ERROR: tcMod stage before texture in shader '%s'\n", shader.name );
		return;
	}


	if ( image->target == GL_TEXTURE_CUBE_MAP_ARB ) {
		if ( !Q_stricmp( token, "negate" ) || !Q_stricmp( token, "reverse" ) )
			goto invertCube;
		if ( !Q_stricmp( token, "bumpmapFrame" ) ) {
			tm->type = TMOD_BUMPMAP_FRAME;
			shader.needsFlags |= 2;
			goto modifierComplete;
		}
unknown:
		ri.Printf( PRINT_WARNING, "WARNING: unknown or invalid tcMod '%s' in shader '%s'\n", token, shader.name );
		goto modifierComplete;
invertCube:
		tm->type = TMOD_NEGATE;
		goto modifierComplete;
	}

	{
		if ( !Q_stricmp( token, "swap" ) ) {
			tm->type = TMOD_SWAP;
			goto modifierComplete;
		}
		if ( !Q_stricmp( token, "turb" ) ) {
			token = Com_ParseOnLine( text );
			if ( !*token ) {
				ri.Printf( PRINT_WARNING, "WARNING: missing tcMod turb parms in shader '%s'\n", shader.name );
				return;
			}
			tm->wave.base = atof( token );
			token = Com_ParseOnLine( text );
			if ( !*token ) {
				ri.Printf( PRINT_WARNING, "WARNING: missing tcMod turb in shader '%s'\n", shader.name );
				return;
			}
			tm->wave.amplitude = atof( token );
			token = Com_ParseOnLine( text );
			if ( !*token ) {
				ri.Printf( PRINT_WARNING, "WARNING: missing tcMod turb in shader '%s'\n", shader.name );
				return;
			}
			tm->wave.phase = atof( token );
			token = Com_ParseOnLine( text );
			if ( !*token ) {
				ri.Printf( PRINT_WARNING, "WARNING: missing tcMod turb in shader '%s'\n", shader.name );
				return;
			}
			tm->wave.frequency = atof( token );
			tm->type = TMOD_TURBULENT;
			shader.needsFlags |= 1;
			goto modifierComplete;
		}
	}


	if ( !Q_stricmp( token, "scale" ) ) {
		token = Com_ParseOnLine( text );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing scale parms in shader '%s'\n", shader.name );
			return;
		}
		tm->scale[0] = atof( token );
		token = Com_ParseOnLine( text );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing scale parms in shader '%s'\n", shader.name );
			return;
		}
		tm->scale[1] = atof( token );
		tm->type = TMOD_SCALE;
		goto modifierComplete;
	}
	if ( !Q_stricmp( token, "scroll" ) ) {
		token = Com_ParseOnLine( text );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing scale scroll parms in shader '%s'\n", shader.name );
			return;
		}
		tm->scroll[0] = atof( token );
		token = Com_ParseOnLine( text );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing scale scroll parms in shader '%s'\n", shader.name );
			return;
		}
		tm->scroll[1] = atof( token );
		tm->type = TMOD_SCROLL;
		shader.needsFlags |= 1;
		goto modifierComplete;
	}
	if ( !Q_stricmp( token, "stretch" ) ) {
		token = Com_ParseOnLine( text );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing stretch parms in shader '%s'\n", shader.name );
			return;
		}
		tm->wave.func = NameToGenFunc( token );
		token = Com_ParseOnLine( text );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing stretch parms in shader '%s'\n", shader.name );
			return;
		}
		tm->wave.base = atof( token );
		token = Com_ParseOnLine( text );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing stretch parms in shader '%s'\n", shader.name );
			return;
		}
		tm->wave.amplitude = atof( token );
		token = Com_ParseOnLine( text );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing stretch parms in shader '%s'\n", shader.name );
			return;
		}
		tm->wave.phase = atof( token );
		token = Com_ParseOnLine( text );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing stretch parms in shader '%s'\n", shader.name );
			return;
		}
		tm->wave.frequency = atof( token );
		tm->type = TMOD_STRETCH;
		shader.needsFlags |= 1;
		goto modifierComplete;
	}
	if ( !Q_stricmp( token, "transform" ) ) {
		token = Com_ParseOnLine( text );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing transform parms in shader '%s'\n", shader.name );
			return;
		}
		tm->matrix[0][0] = atof( token );
		token = Com_ParseOnLine( text );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing transform parms in shader '%s'\n", shader.name );
			return;
		}
		tm->matrix[0][1] = atof( token );
		token = Com_ParseOnLine( text );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing transform parms in shader '%s'\n", shader.name );
			return;
		}
		tm->matrix[1][0] = atof( token );
		token = Com_ParseOnLine( text );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing transform parms in shader '%s'\n", shader.name );
			return;
		}
		tm->matrix[1][1] = atof( token );
		token = Com_ParseOnLine( text );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing transform parms in shader '%s'\n", shader.name );
			return;
		}
		tm->translate[0] = atof( token );
		token = Com_ParseOnLine( text );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing transform parms in shader '%s'\n", shader.name );
			return;
		}
		tm->translate[1] = atof( token );
		tm->type = TMOD_TRANSFORM;
		goto modifierComplete;
	}
	if ( !Q_stricmp( token, "rotate" ) ) {
		token = Com_ParseOnLine( text );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing tcMod rotate parms in shader '%s'\n", shader.name );
			return;
		}
		tm->rotateSpeed = atof( token );
		tm->type = TMOD_ROTATE;
		shader.needsFlags |= 1;
		goto modifierComplete;
	}
	if ( !Q_stricmp( token, "entityTranslate" ) ) {
		tm->type = TMOD_ENTITY_TRANSLATE;
		goto modifierComplete;
	}

	goto unknown;
modifierComplete:
	++*numTexMods;
}

/* texEnvCombine sources by name: the operand (C / A, optionally 1 - ) on GL_TEXTURE,
 * GL_CONSTANT_ARB, GL_PRIMARY_COLOR_ARB and GL_PREVIOUS_ARB. */
typedef struct {
	const char  *name;
	unsigned int source;
	unsigned int operand;
	int          isAlpha;
} tr_texEnvCombineSource_t;

const tr_texEnvCombineSource_t texEnvCombineSources[16] = {
	{ "Ct",    GL_TEXTURE, GL_SRC_COLOR, 0 },
	{ "1-Ct",  GL_TEXTURE, GL_ONE_MINUS_SRC_COLOR, 0 },
	{ "At",    GL_TEXTURE, GL_SRC_ALPHA, 1 },
	{ "1-At",  GL_TEXTURE, GL_ONE_MINUS_SRC_ALPHA, 1 },
	{ "Cc",    GL_CONSTANT_ARB, GL_SRC_COLOR, 0 },
	{ "1-Cc",  GL_CONSTANT_ARB, GL_ONE_MINUS_SRC_COLOR, 0 },
	{ "Ac",    GL_CONSTANT_ARB, GL_SRC_ALPHA, 1 },
	{ "1-Ac",  GL_CONSTANT_ARB, GL_ONE_MINUS_SRC_ALPHA, 1 },
	{ "Cf",    GL_PRIMARY_COLOR_ARB, GL_SRC_COLOR, 0 },
	{ "1-Cf",  GL_PRIMARY_COLOR_ARB, GL_ONE_MINUS_SRC_COLOR, 0 },
	{ "Af",    GL_PRIMARY_COLOR_ARB, GL_SRC_ALPHA, 1 },
	{ "1-Af",  GL_PRIMARY_COLOR_ARB, GL_ONE_MINUS_SRC_ALPHA, 1 },
	{ "Cp",    GL_PREVIOUS_ARB, GL_SRC_COLOR, 0 },
	{ "1-Cp",  GL_PREVIOUS_ARB, GL_ONE_MINUS_SRC_COLOR, 0 },
	{ "Ap",    GL_PREVIOUS_ARB, GL_SRC_ALPHA, 1 },
	{ "1-Ap",  GL_PREVIOUS_ARB, GL_ONE_MINUS_SRC_ALPHA, 1 }
};

static const int tr_texEnvArgSwap[6] = { 0, 1, 4, 5, 2, 3 };

int ParseTexEnvCombineFunction( texEnvEquation_t *func, int isAlpha, char **data_p ) {
	char  *token;
	int    numArgs;
	int    argIndex;
	int    oneMinus;
	char   expected[2];

	expected[0] = 0;
	expected[1] = 0;

	if ( !MatchShaderTokenOnLine( data_p, "=", "texEnvCombine funxtion" ) )
		return 0;
	token = Com_ParseOnLine( data_p );
	if ( !*token ) {
		ri.Printf( PRINT_WARNING, "WARNING: missing equation name in texEnvCombine function in shader '%s'\n", shader.name );
		return 0;
	}

	if ( !Q_stricmp( token, "REPLACE" ) ) {
		func->function = GL_REPLACE;
		numArgs = 1;
	} else if ( !Q_stricmp( token, "MODULATE" ) ) {
		func->function = GL_MODULATE;
		numArgs = 2;
	} else if ( !Q_stricmp( token, "ADD" ) ) {
		func->function = GL_ADD;
		numArgs = 2;
	} else if ( !Q_stricmp( token, "ADD_SIGNED_ARB" ) ) {
		func->function = GL_ADD_SIGNED_ARB;
		numArgs = 2;
	} else if ( !Q_stricmp( token, "SUBTRACT_ARB" ) ) {
		func->function = GL_SUBTRACT_ARB;
		numArgs = 2;
	} else if ( !Q_stricmp( token, "INTERPOLATE_ARB" ) ) {
		func->function = GL_INTERPOLATE_ARB;
		numArgs = 3;
	} else if ( !Q_stricmp( token, "DOT3_RGB_ARB" ) ) {
		if ( !g_bStageRequires[9] ) {
			ri.Printf( PRINT_WARNING, "WARNING: shader '%s' uses DOT3_RGB_ARB without 'requires GL_ARB_texture_env_dot3'\n", shader.name );
			return 0;
		}
		if ( isAlpha ) {
			ri.Printf( PRINT_WARNING, "WARNING: DOT3_RGB_ARB only valid for rgb channel\n" );
			return 0;
		}
		func->function = GL_DOT3_RGB_ARB;
		numArgs = 2;
	} else if ( !Q_stricmp( token, "DOT3_RGBA_ARB" ) ) {
		if ( !g_bStageRequires[9] ) {
			ri.Printf( PRINT_WARNING, "WARNING: shader '%s' uses DOT3_RGBA_ARB without 'requires GL_ARB_texture_env_dot3'\n", shader.name );
			return 0;
		}
		if ( isAlpha ) {
			ri.Printf( PRINT_WARNING, "WARNING: DOT3_RGBA_ARB only valid for rgb channel\n" );
			return 0;
		}
		func->function = GL_DOT3_RGBA_ARB;
		numArgs = 2;
	} else {
		ri.Printf( PRINT_WARNING, "WARNING: unknown equation name '%s' in texEnvCombine in shader '%s'\n", token, shader.name );
		return 0;
	}

	if ( !MatchShaderTokenOnLine( data_p, "(", "texEnvCombine function" ) )
		return 0;

	for ( argIndex = 0; argIndex < numArgs; argIndex++ ) {
		token = Com_ParseOnLine( data_p );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing argument in texEnvCombine function in shader '%s'\n", shader.name );
			return 0;
		}

		oneMinus = 0;
		if ( !Q_stricmp( token, "1" ) ) {
			oneMinus = 1;
			if ( !MatchShaderTokenOnLine( data_p, "-", "after 1 for 1 - source in texEnvCombine function:" ) )
				return 0;
			if ( argIndex == 2 ) {
				ri.Printf( PRINT_WARNING, "WARNING: the third argument cannot be 1 - source for texEnvCombine function in shader '%s'\n", shader.name );
				return 0;
			}
			token = Com_ParseOnLine( data_p );
			if ( !*token ) {
				ri.Printf( PRINT_WARNING, "WARNING: missing source for 1 - source in texEnvCombine function in shader '%s'\n", shader.name );
				return 0;
			}
		}

		if ( !token[1] || token[2] ) {
			ri.Printf( PRINT_WARNING, "WARNING: '%s' is not a valid source for texEnvCombine function in shader '%s'\n", token, shader.name );
			return 0;
		}
		if ( token[0] == 'C' ) {
			if ( isAlpha ) {
				ri.Printf( PRINT_WARNING, "WARNING: '%s' is not a valid source for texEnvCombine alpha function in shader '%s'\n", token, shader.name );
				return 0;
			}
			if ( argIndex == 2 ) {
				ri.Printf( PRINT_WARNING, "WARNING: the third argument must be an alpha for texEnvCombine function in shader '%s'\n", shader.name );
				return 0;
			}
			func->operand[argIndex] = ( oneMinus != 0 ) + GL_SRC_COLOR;
		} else {
			if ( token[0] != 'A' ) {
				ri.Printf( PRINT_WARNING, "WARNING: '%s' is not a valid source for texEnvCombine function in shader '%s'\n", token, shader.name );
				return 0;
			}
			func->operand[argIndex] = ( oneMinus != 0 ) + GL_SRC_ALPHA;
		}
		if ( token[1] == 't' )
			func->source[argIndex] = GL_TEXTURE;
		else if ( token[1] == 'c' )
			func->source[argIndex] = GL_CONSTANT_ARB;
		else if ( token[1] == 'f' )
			func->source[argIndex] = GL_PRIMARY_COLOR_ARB;
		else if ( token[1] == 'p' )
			func->source[argIndex] = GL_PREVIOUS_ARB;
		else {
			ri.Printf( PRINT_WARNING, "WARNING: '%s' is not a valid source for texEnvCombine function in shader '%s'\n", token, shader.name );
			return 0;
		}

		expected[0] = ( argIndex + 1 == numArgs ) ? ')' : ',';
		if ( !MatchShaderTokenOnLine( data_p, expected, "texEnvCombine function" ) )
			return 0;
	}


	func->scale = 1.0f;
	token = Com_ParseOnLine( data_p );
	if ( token[0] ) {
		char  *scale;
		float scaleVal;

		if ( token[0] != '*' ) {
			ri.Printf( PRINT_WARNING, "WARNING: unknown token '%s' following texEnvCombine function in shader '%s'\n", token, shader.name );
			return 0;
		}
		scale = Com_ParseOnLine( data_p );
		if ( !*scale ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing scale for texEnvCombine function in shader '%s'\n", shader.name );
			return 0;
		}
		scaleVal = atof( scale );
		func->scale = scaleVal;
		if ( scaleVal != 1.0f && scaleVal != 2.0f && scaleVal != 4.0f ) {
			ri.Printf( PRINT_WARNING, "WARNING: bad scale '%s' for texEnvCombine function in shader '%s'\n", scale, shader.name );
			return 0;
		}
	}
	return 1;
}

int ParseTextureEnvCombine( textureBundle_t *bundle, char **data_p ) {
	texEnvCombine_t *tex;
	char *token;

	bundle->textureEnvMode = GL_COMBINE_ARB;
	tex = (texEnvCombine_t *)ri.Hunk_Alloc( 80 );
	bundle->texEnvCombine = tex;
	bundle->texEnvCombine->rgb.function   = GL_REPLACE;
	bundle->texEnvCombine->rgb.scale = 1.0f;
	bundle->texEnvCombine->rgb.source[0]   = GL_TEXTURE;
	bundle->texEnvCombine->rgb.source[1]   = GL_TEXTURE;
	bundle->texEnvCombine->rgb.source[2]   = GL_TEXTURE;
	bundle->texEnvCombine->rgb.operand[0]   = GL_SRC_COLOR;
	bundle->texEnvCombine->rgb.operand[1]   = GL_SRC_COLOR;
	bundle->texEnvCombine->rgb.operand[2]   = GL_SRC_ALPHA;
	bundle->texEnvCombine->alpha.function   = GL_REPLACE;
	bundle->texEnvCombine->alpha.scale = 1.0f;
	bundle->texEnvCombine->alpha.source[0]   = GL_TEXTURE;
	bundle->texEnvCombine->alpha.source[1]   = GL_TEXTURE;
	bundle->texEnvCombine->alpha.source[2]   = GL_TEXTURE;
	bundle->texEnvCombine->alpha.operand[0]   = GL_SRC_ALPHA;
	bundle->texEnvCombine->alpha.operand[1]   = GL_SRC_ALPHA;
	bundle->texEnvCombine->alpha.operand[2]   = GL_SRC_ALPHA;

	if ( !MatchShaderToken( data_p, "{", "texEnvCombine" ) )
		return 0;


	Com_SkipRestOfLine( data_p );

	bundle->texEnvCombine->color[0]  = 1.0f;
	bundle->texEnvCombine->color[1]  = 1.0f;
	bundle->texEnvCombine->color[2]  = 1.0f;
	bundle->texEnvCombine->color[3] = 1.0f;

	token = Com_Parse( data_p );

	if ( *token && !Q_stricmp( token, "const" ) ) {
		char *g, *b;

		if ( !MatchShaderTokenOnLine( data_p, "=", "texEnvCombine const" )
			|| !MatchShaderTokenOnLine( data_p, "(", "texEnvCombine const" ) )
			return 0;
		token = Com_ParseOnLine( data_p );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing color in texEnvCombine const in shader '%s'\n", shader.name );
			return 0;
		}
		bundle->texEnvCombine->color[0] = atof( token );
		g = Com_ParseOnLine( data_p );
		if ( !*g ) {
			ri.Printf( PRINT_WARNING, "WARNING: truncated color in texEnvCombine const in shader '%s'\n", shader.name );
			return 0;
		}
		bundle->texEnvCombine->color[1] = atof( g );
		b = Com_ParseOnLine( data_p );
		if ( !*b ) {
			ri.Printf( PRINT_WARNING, "WARNING: truncated color in texEnvCombine const in shader '%s'\n", shader.name );
			return 0;
		}
		bundle->texEnvCombine->color[2] = atof( b );

		token = Com_ParseOnLine( data_p );
		if ( *token && *token != ')' ) {
			bundle->texEnvCombine->color[3] = atof( token );
			token = Com_Parse( data_p );
		}
		if ( *token != ')' ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing ')' in texEnvCombine const in shader '%s'\n", shader.name );
			return 0;
		}


		token = Com_ParseOnLine( data_p );
		if ( *token ) {
			if ( *token != '*' ) {
				ri.Printf( PRINT_WARNING, "WARNING: unexpected '%s' in texEnvCombine const in shader '%s'\n", token, shader.name );
				return 0;
			}
			token = Com_ParseOnLine( data_p );
			if ( Q_stricmp( token, "identityLighting" ) ) {
				ri.Printf( PRINT_WARNING, "WARNING: expected 'identityLighting' in texEnvCombine const in shader '%s'\n", shader.name );
				return 0;
			}
			bundle->texEnvCombine->color[0] = tr.identityLight * bundle->texEnvCombine->color[0];
			bundle->texEnvCombine->color[1] = tr.identityLight * bundle->texEnvCombine->color[1];
			bundle->texEnvCombine->color[2] = tr.identityLight * bundle->texEnvCombine->color[2];
		}
		token = Com_Parse( data_p );
	}

	if ( !*token || Q_stricmp( token, "rgb" ) ) {
		ri.Printf( PRINT_WARNING, "WARNING: missing 'rgb' equation in texEnvCombine in shader '%s'\n", shader.name );
		return 0;
	}
	if ( !ParseTexEnvCombineFunction( &bundle->texEnvCombine->rgb, 0, data_p ) )
		return 0;

	token = Com_Parse( data_p );
	if ( *token && !Q_stricmp( token, "alpha" ) ) {
		if ( bundle->texEnvCombine->rgb.function == GL_DOT3_RGBA_ARB ) {
			ri.Printf( PRINT_WARNING, "WARNING: alpha not allowed in texEnvCombine if rgb is DOT3_RGBA_ARB in shader '%s'\n", shader.name );
			return 0;
		}
		if ( !ParseTexEnvCombineFunction( &bundle->texEnvCombine->alpha, 1, data_p ) )
			return 0;
		token = Com_Parse( data_p );
	} else {
		bundle->texEnvCombine->alpha.function   = GL_REPLACE;
		bundle->texEnvCombine->alpha.scale = 1.0f;
		bundle->texEnvCombine->alpha.source[0]   = GL_TEXTURE;
		bundle->texEnvCombine->alpha.operand[0]   = GL_SRC_ALPHA;
	}

	if ( *token != '}' ) {
		ri.Printf( PRINT_WARNING, "WARNING: missing '}' in texEnvCombine in shader '%s'\n", shader.name );
		return 0;
	}
	return 1;
}

typedef struct shaderRequiresOperand_s {
	int    kind;         /* 0 unresolved, 1 non-numeric, 2 numeric */
	short  dependency;   /* index into g_bStageRequires, -1 none */
	short  notCount;     /* number of leading '!' */
	char   value[248];
} shaderRequiresOperand_t;

int ParseStageRequirementsOperand( char **data_p, shaderRequiresOperand_t *op ) {
	const char *string;
	int         digitBase;
	int         len;

	op->kind = 0;
	op->dependency = -1;
	op->notCount = 0;

nextToken:
	string = Com_ParseOnLine( data_p );
	if ( !*string )
		return 0;

	if ( *string == '!' ) {
		while ( ++op->notCount != 0 ) {
			++string;
			if ( *string != '!' ) {
				if ( !*string )
					goto nextToken;
				goto processString;
			}
		}
		return 0;
	}

processString:
	if ( !Q_stricmp( string, "GL_MAX_TEXTURE_UNITS_ARB" ) ) {
		op->dependency = 0;
		op->kind = 2;
		if ( qgls_ActiveTextureARB ) {
			_itoa( glConfig.maxActiveTextures, op->value, 10 );
			string = op->value;
		} else
			string = "1";
	} else if ( !Q_stricmp( string, "GL_ARB_texture_cube_map" ) ) {
		op->dependency = 6;
		op->kind = 2;
		_itoa( glConfig.textureCubeMap, op->value, 10 );
		string = op->value;
	} else if ( !Q_stricmp( string, "GL_ARB_texture_env_add" ) ) {
		op->dependency = 7;
		op->kind = 2;
		_itoa( glConfig.textureEnvAddAvailable, op->value, 10 );
		string = op->value;
	} else if ( !Q_stricmp( string, "GL_ARB_texture_env_combine" ) ) {
		op->dependency = 8;
		op->kind = 2;
		_itoa( glConfig.textureEnvCombine, op->value, 10 );
		string = op->value;
	} else if ( !Q_stricmp( string, "GL_ARB_texture_env_dot3" ) ) {
		op->dependency = 9;
		op->kind = 2;
		_itoa( glConfig.textureEnvDot3, op->value, 10 );
		string = op->value;
	} else if ( !Q_stricmp( string, "GL_ARB_vertex_program" ) ) {
		op->dependency = 10;
		op->kind = 2;
		_itoa( glConfig.ARBVertexProgram, op->value, 10 );
		string = op->value;
	} else if ( !Q_stricmp( string, "GL_NV_register_combiners" ) ) {
		op->dependency = 11;
		op->kind = 2;
		_itoa( glConfig.NVRegisterCombiners >= 1, op->value, 10 );
		string = op->value;
	} else if ( !Q_stricmp( string, "GL_NV_register_combiners2" ) ) {
		op->dependency = 12;
		op->kind = 2;
		_itoa( glConfig.NVRegisterCombiners >= 2, op->value, 10 );
		string = op->value;
	} else if ( !Q_stricmp( string, "GL_NV_texture_shader" ) ) {
		op->dependency = 13;
		op->kind = 2;
		_itoa( glConfig.NVTextureShader, op->value, 10 );
		string = op->value;
	} else if ( !Q_stricmp( string, "GL_ATI_fragment_shader" ) ) {
		op->dependency = 14;
		op->kind = 2;
		_itoa( glConfig.ATIFragmentShader, op->value, 10 );
		string = op->value;
	} else if ( !Q_stricmp( string, "cvar" ) ) {
		char *name = Com_ParseOnLine( data_p );
		cvar_t *cv;
		if ( !isalpha( *name ) && *name != '_' )
			return 0;
		cv = ri.Cvar_Get( name, "", 32 );
		if ( !Q_stricmp( cv->name, "BADNAME" ) )
			return 0;
		string = cv->string;
	}

	digitBase = 0;
	len = strlen( string );
	if ( !len ) {
		op->kind = 1;
		goto finalize;
	}
	op->kind = 2;
	if ( *string == '-' || *string == '+' )
		digitBase = 1;
	for ( ; digitBase < len; ++digitBase ) {
		if ( !isdigit( string[digitBase] ) && string[digitBase] != '.' ) {
			op->kind = 1;
			break;
		}
	}

finalize:
	if ( op->notCount ) {
		op->kind = 2;
		op->value[1] = 0;
		if ( op->notCount & 1 )
			op->value[0] = atof( string ) == 0.0 ? '1' : '0';
		else
			op->value[0] = atof( string ) != 0.0 ? '1' : '0';
	} else {
		strncpy( op->value, string, sizeof( op->value ) - 1 );
		op->value[sizeof( op->value ) - 1] = 0;
	}
	return 1;
}

void UpdateRequiresCondition( shaderRequiresOperand_t *depOp, shaderRequiresOperand_t *valOp, int op ) {
	shaderRequiresOperand_t *swap;
	float val;
	float  valF;
	int    depIndex;
	int    units;

	/* swap the parameters in place when the first is not the dependency */
	if ( depOp->dependency < 0 ) {
		if ( valOp->dependency < 0 )
			return;
		swap  = depOp;
		depOp = valOp;
		valOp = swap;
		op    = tr_texEnvArgSwap[op];
	} else if ( valOp->dependency >= 0 )
		return;

	if ( valOp->kind != 2 )
		return;
	val  = atof( valOp->value );
	valF = (float)val;
	if ( (float)(int)val != valF )
		return;

	depIndex = depOp->dependency;
	if ( depIndex != 0 ) {
		switch ( op ) {
			case 0:
				if ( depOp->notCount & 1 ) {
					if ( valF != 0.0f ) return;
				} else if ( valF == 0.0f ) return;
				break;
			case 1:
				if ( depOp->notCount & 1 ) {
					if ( valF == 0.0f ) return;
				} else if ( valF != 0.0f ) return;
				break;
			default: return;
		}
		g_bStageRequires[depIndex] = 1;
		return;
	}

	if ( depOp->notCount ) return;
	switch ( op ) {
		case 0: case 5:
			for ( units = 3; units <= 8; ++units ) {
				if ( (float)units == valF ) {
					g_bStageRequires[units-3] = 1;
					return;
				}
			}
			return;
		case 4:
			for ( units = 3; units <= 8; ++units ) {
				if ( (float)(units-1) == valF ) {
					g_bStageRequires[units-3] = 1;
					return;
				}
			}
			return;
		default: return;
	}
}

qboolean ParseStageRequirements( char **data_p, qboolean fromOr ) {
	shaderRequiresOperand_t op1;
	shaderRequiresOperand_t op2;
	char *op;
	char  opStr[8];

	if ( !ParseStageRequirementsOperand( data_p, (shaderRequiresOperand_t *)&op1 ) ) {
		ri.Error( ERR_DROP, "\x15" "^1bad or missing arguments to 'requires' in shader '%s'\n", shader.name );
		return 1;
	}

	op = Com_ParseOnLine( data_p );
	if ( *op && strcmp( op, "||" ) ) {
		int    cmpCode;
		qboolean result;
		long double val1;
		long double val2;
		char  *next;

		if ( strlen( op ) > 7 ) {
			ri.Error( ERR_DROP, "\x15" "^1bad operator '%s' in 'requires' in shader '%s'\n", shader.name );
			return 1;
		}
		strcpy( opStr, op );
		if ( !ParseStageRequirementsOperand( data_p, (shaderRequiresOperand_t *)&op2 ) ) {
			ri.Error( ERR_DROP, "\x15" "^1bad or missing second operand to 'requires' in shader '%s'\n", shader.name );
			return 1;
		}
		if ( op1.kind != op2.kind )
			ri.Printf( PRINT_WARNING, "WARNING: operands to 'requires' in shader '%s' have different types, comparing as strings\n", shader.name );

		if ( !strcmp( opStr, "==" ) ) {
			cmpCode = 0;
			val1 = atof( op1.value );
			val2 = atof( op2.value );
			result = ( val2 == val1 );
		} else if ( !strcmp( opStr, "!=" ) ) {
			cmpCode = 1;
			val1 = atof( op1.value );
			val2 = atof( op2.value );
			result = ( val2 != val1 );
		} else if ( !strcmp( opStr, ">" ) ) {
			cmpCode = 4;
			val1 = atof( op1.value );
			val2 = atof( op2.value );
			result = ( val2 < val1 );
		} else if ( !strcmp( opStr, ">=" ) ) {
			cmpCode = 5;
			val1 = atof( op1.value );
			val2 = atof( op2.value );
			result = ( val2 <= val1 );
		} else if ( !strcmp( opStr, "<" ) ) {
			cmpCode = 2;
			val1 = atof( op1.value );
			val2 = atof( op2.value );
			result = ( val2 > val1 );
		} else if ( !strcmp( opStr, "<=" ) ) {
			cmpCode = 3;
			val1 = atof( op1.value );
			val2 = atof( op2.value );
			result = ( val2 >= val1 );
		} else {
			ri.Error( ERR_DROP, "\x15" "^1unknown operator '%s' in 'requires' for shader '%s'\n", opStr, shader.name );
			return 1;
		}

		next = Com_ParseOnLine( data_p );
		if ( *next && !strcmp( next, "||" ) )
			result |= ParseStageRequirements( data_p, 1 );
		else if ( fromOr == qfalse )
			UpdateRequiresCondition( (shaderRequiresOperand_t *)&op1, (shaderRequiresOperand_t *)&op2, cmpCode );
		return result;
	}

	{
		qboolean single = ( atof( op1.value ) != 0.0 );
		if ( *op )
			single |= ParseStageRequirements( data_p, 1 );
		else if ( !fromOr && op1.dependency >= 0 && op1.dependency && op1.dependency != 1 && !( op1.notCount & 1 ) )
			g_bStageRequires[op1.dependency] = 1;
		return single;
	}
}

int ParseImage( char **data_p, int allowTextureName, int loadImage, int imageTrack, const float *colorScale, image_t **outImage ) {
	unsigned int flags;
	char        *token;
	char        *sub;
	qboolean     only16bit;
	qboolean     only32bit;
	float        heightmapScale;

	*outImage = 0;
	flags = ( (unsigned int)shader.flags >> 7 ) & 4;
	if ( ( shader.flags & SHADER_NOPICMIP ) == 0 )
		flags |= 2;
	if ( ((unsigned int)shader.flags & SHADER_NOMIPMAPS) == 0 )
		flags |= 1;
	only16bit = 0;
	only32bit = 0;
	heightmapScale = 1.0f;


	for ( ;; ) {
		token = Com_ParseOnLine( data_p );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing image name in shader %s\n", shader.name );
			return 0;
		}

		if ( !Q_stricmp( token, "nopicmip" ) )
			flags &= ~2;
		else if ( !Q_stricmp( token, "picmip" ) )
			flags |= 2;
		else if ( !Q_stricmp( token, "nomipmaps" ) )
			flags &= ~1;
		else if ( !Q_stricmp( token, "mipmaps" ) )
			flags |= 1;
		else if ( !Q_stricmp( token, "clamp" ) )
			flags |= 0x30;
		else if ( !Q_stricmp( token, "clampx" ) || !Q_stricmp( token, "clamps" ) )
			flags |= 0x10;
		else if ( !Q_stricmp( token, "clampy" ) || !Q_stricmp( token, "clampt" ) )
			flags |= 0x20;
		else if ( !Q_stricmp( token, "heightToNormal" ) ) {
			char  *scaleTok;

			flags |= 0x40;
			scaleTok = Com_ParseOnLine( data_p );
			heightmapScale = atof( scaleTok );
			if ( heightmapScale == 0.0f ) {
				Com_UngetToken();
				heightmapScale = 1.0f;
			}
		} else if ( !Q_stricmp( token, "only16bit" ) )
			only16bit = 1;
		else if ( !Q_stricmp( token, "only32bit" ) )
			only32bit = 1;
		else if ( !Q_stricmp( token, "noopt" ) )
			flags |= 0x100;
		else
			break;
	}

	if ( !Q_stricmp( token, "$lightmap" ) ) {
		if ( colorScale ) {
			ri.Printf( PRINT_WARNING, "WARNING: shader '%s' tried to use multiplyImage with image '%s'\n", shader.name, token );
			return 0;
		}
		shader.needsFlags |= 0x20;
		if ( shader.lightmapIndex < 0 )
			*outImage = tr.identityLightImage;
		else
			*outImage = tr.lightmaps[shader.lightmapIndex];
		return 1;
	}

	if ( !Q_stricmp( token, "$whiteimage" ) || !Q_stricmp( token, "*white" ) ) {
		if ( colorScale ) {
			ri.Printf( PRINT_WARNING, "WARNING: shader '%s' tried to use multiplyImage with image '%s'\n", shader.name, token );
			return 0;
		}
		shader.needsFlags |= 0x10;
		*outImage = tr.whiteImage;
		return 1;
	}
	if ( !Q_stricmp( token, "$dlight" ) ) {
		if ( colorScale ) {
			ri.Printf( PRINT_WARNING, "WARNING: shader '%s' tried to use multiplyImage with image '%s'\n", shader.name, token );
			return 0;
		}
		*outImage = tr.dlightImage;
		return 1;
	}
	if ( !Q_stricmp( token, "$screen" ) ) {
		if ( colorScale ) {
			ri.Printf( PRINT_WARNING, "WARNING: shader '%s' tried to use multiplyImage with image '%s'\n", shader.name, token );
			return 0;
		}
		*outImage = tr.screenImage;
		return 1;
	}

	if ( ( flags & 0x40 ) != 0 || !r_graymap->integer
		|| shader.lightmapIndex == -4 || shader.lightmapIndex == -2 ) {
		if ( !Q_stricmp( token, "$texturename" ) ) {
			shader.needsFlags |= 0x10;
			if ( !allowTextureName ) {
				ri.Printf( PRINT_WARNING, "WARNING: $texturename used in shader '%s', which is not a shader type file\n", shader.name );
				return 0;
			}
			sub = Com_ParseOnLine( data_p );
			if ( !Q_stricmp( sub, "+" ) )
				token = Com_ParseOnLine( data_p );
			else
				token = "";
			*outImage = R_FindImageFile( token, GL_TEXTURE_2D, flags, 10, colorScale, heightmapScale );
		}
	} else {
		shader.needsFlags |= 0x10;
		*outImage = tr.grayImage;
	}


	if ( only16bit ) {
		if ( only32bit ) {
			ri.Printf( PRINT_WARNING, "WARNING: only16bit and only32bit are mutually exclusive in shader %s\n", shader.name );
			return 0;
		}
		if ( glConfig.colorBits > 16 )
			return 1;
	} else if ( only32bit && glConfig.colorBits <= 16 ) {
		return 1;
	}

	if ( loadImage && !*outImage ) {
		if ( tr.delayedImageGroup && shader.lightmapIndex == -1 )
			flags &= ~0x80;
		*outImage = R_FindImageFile( token, GL_TEXTURE_2D, flags, imageTrack, colorScale, heightmapScale );
		if ( !*outImage ) {
			ri.Printf( PRINT_WARNING, "WARNING: Couldn't load image '%s' in shader %s\n", token, shader.name );
			return 0;
		}
	}
	return 1;
}

float ParseWaterMapPositiveFloat( const char *paramName, char **data_p, float *outValue ) {
	char  *token;
	float val;

	token = Com_ParseOnLine( data_p );
	if ( !token[0] ) {
		ri.Printf( PRINT_WARNING, "WARNING: waterMap missing %s in shader %s\n", (const char *)paramName, shader.name );
		return 0.0f;
	}
	val = atof( token );
	*outValue = val;
	if ( val <= 0.0f ) {
		ri.Printf( PRINT_WARNING, "WARNING: %s must be > 0 in waterMap in shader %s\n", (const char *)paramName, shader.name );
		return 0.0f;
	}
	return 1.0f;
}

float ParseWaterMapFloat( const char *paramName, char **data_p, float *outValue ) {
	char *token;

	token = Com_ParseOnLine( data_p );
	if ( !token[0] ) {
		ri.Printf( PRINT_WARNING, "WARNING: waterMap missing %s in shader %s\n", paramName, shader.name );
		return 0.0f;
	}
	*outValue = atof( token );
	return 1.0f;
}

int ParseWaterMapInt( const char *paramName, char **data_p, int minValue, int maxValue, int *outValue ) {
	char *token;
	int   value;

	token = Com_ParseOnLine( data_p );
	if ( !token[0] ) {
		ri.Printf( PRINT_WARNING, "WARNING: waterMap missing %s in shader %s\n", paramName, shader.name );
		return 0;
	}
	value = Q_atoi( token );
	*outValue = value;
	if ( value < minValue || value > maxValue ) {
		ri.Printf( PRINT_WARNING, "WARNING: %s must be >= %i and <= %i in waterMap in shader %s\n", paramName, minValue, maxValue, shader.name );
		return 0;
	}
	if ( ( ( value - 1 ) & value ) != 0 ) {
		ri.Printf( PRINT_WARNING, "WARNING: %s must be a power of 2 in waterMap in shader %s\n", paramName, shader.name );
		return 0;
	}
	return 1;
}

int ParseWaterMap( shaderStage_t *stage, char **data_p, int bundleIndex ) {
	water_t *waterTexture;
	int   width;
	int   height;
	float horizLength;
	float vertLength;
	float windVelocity;
	float amplitude;
	float windDir[2];
	water_t config;

	if ( !ParseWaterMapInt( "texture width", data_p, 4, 256, &width ) )
		return 0;
	if ( !ParseWaterMapInt( "texture width", data_p, 4, 256, &height ) )
		return 0;
	if ( ParseWaterMapPositiveFloat( "horizontal world length", data_p, &horizLength ) == 0.0f )
		return 0;
	if ( ParseWaterMapPositiveFloat( "vertical world length", data_p, &vertLength ) == 0.0f )
		return 0;
	if ( ParseWaterMapPositiveFloat( "wind velocity", data_p, &windVelocity ) == 0.0f )
		return 0;
	if ( ParseWaterMapFloat( "wind x direction", data_p, &windDir[0] ) == 0.0f )
		return 0;
	if ( ParseWaterMapFloat( "wind y direction", data_p, &windDir[1] ) == 0.0f )
		return 0;
	if ( VectorNormalize2D( windDir ) == 0.0f ) {
		ri.Printf( PRINT_WARNING, "WARNING: wind direction is 0 0 in waterMap in shader %s\n", shader.name );
		return 0;
	}
	if ( ParseWaterMapPositiveFloat( "amplitude", data_p, &amplitude ) == 0.0f )
		return 0;

	config.M = width;
	config.N = height;
	config.Lx = horizLength;
	config.Lz = vertLength;
	config.gravity  = 800.0f;
	config.windvel = windVelocity;
	config.winddir[0] = windDir[0];
	config.winddir[1] = windDir[1];
	config.amplitude = amplitude;

	waterTexture = R_GetWaterTexture( &config );
	stage->bundle[bundleIndex].waterMap = waterTexture;
	if ( !waterTexture )
		return 0;
	stage->bundle[bundleIndex].image[0] = waterTexture->image;
	return 1;
}

int ParseNVCullParm( char **data_p, int bundleIndex, shaderStage_t *stage, int paramIndex ) {
	const char *token;

	if ( parseInfo->ungetReady ) {
		parseInfo->ungetReady = qfalse;
		if ( parseInfo->spaceDelimited == qfalse ) {
			token = parseInfo->token;               /* reuse the unget'd token */
		} else {
			*data_p = parseInfo->backup_text;
			parseInfo->lines = parseInfo->backup_lines;
			token = Com_ParseExt( data_p, qfalse );
		}
	} else {
		token = Com_ParseExt( data_p, qfalse );
	}

	if ( !_stricmp( token, "LESS_THAN_ZERO" ) ) {
		stage->bundle[bundleIndex].nvTextureShader->argument.cull[paramIndex] = GL_LESS;
		return 1;
	} else if ( !_stricmp( token, "GEQUAL_TO_ZERO" ) ) {
		stage->bundle[bundleIndex].nvTextureShader->argument.cull[paramIndex] = GL_GEQUAL;
		return 1;
	} else {
		ri.Printf( PRINT_WARNING, "WARNING: shader '%s' - cull argument must be 'LESS_THAN_ZERO' or 'GEQUAL_TO_ZERO'\n", shader.name );
		return 0;
	}
}

int ParseNVFloatParm( char **data_p, int bundleIndex, shaderStage_t *stage, int paramIndex ) {
	const char *token;

	if ( parseInfo->ungetReady ) {
		parseInfo->ungetReady = qfalse;
		if ( parseInfo->spaceDelimited == qfalse ) {
			token = parseInfo->token;
		} else {
			*data_p = parseInfo->backup_text;
			parseInfo->lines = parseInfo->backup_lines;
			token = Com_ParseExt( data_p, qfalse );
		}
	} else {
		token = Com_ParseExt( data_p, qfalse );
	}

	if ( !token[0] ) {
		ri.Printf( PRINT_WARNING, "WARNING: shader '%s' - missing value in 'nvTexShader'\n", shader.name );
		return 0;
	}
	stage->bundle[bundleIndex].nvTextureShader->argument.parameter[paramIndex] = atof( token );
	return 1;
}

int ParseNVTextureInput( int bundleIndex, shaderStage_t *stage, char **data_p, int allowExpand ) {
	textureBundle_t *bundle;
	nvTextureShader_t *prevOp;
	nvTextureShader_t *prevPrevOp;
	unsigned int op;
	char *token;
	int texIndex;

	if ( !bundleIndex ) {
		ri.Printf( PRINT_WARNING, "WARNING: texture op in 'nvTexShader' invalid for first bundle in shader %s\n", shader.name );
		return 0;
	}

	bundle = &stage->bundle[bundleIndex];
	prevOp = stage->bundle[bundleIndex - 1].nvTextureShader;

	if ( !prevOp || prevOp->operation != GL_DOT_PRODUCT_NV ) {
		switch ( bundle->nvTextureShader->operation ) {
			case GL_DOT_PRODUCT_REFLECT_CUBE_MAP_NV:
			case GL_DOT_PRODUCT_CONST_EYE_REFLECT_CUBE_MAP_NV:
				if ( prevOp && prevOp->operation == GL_DOT_PRODUCT_DIFFUSE_CUBE_MAP_NV )
					break;
				ri.Printf( PRINT_WARNING, "WARNING: bundle %i (from 0) must use 'nvTexShader dot3' or 'nvTexShader dot3_diffuse_cubemap' in shader %s\n", bundleIndex - 1, shader.name );
				return 0;
			case GL_DEPENDENT_AR_TEXTURE_2D_NV:
			case GL_DEPENDENT_GB_TEXTURE_2D_NV:
			case GL_DOT_PRODUCT_NV:
				break;
			default:
				ri.Printf( PRINT_WARNING, "WARNING: bundle %i (from 0) must use 'nvTexShader dot3' in shader %s\n", bundleIndex - 1, shader.name );
				return 0;
		}
	}

	op = bundle->nvTextureShader->operation;
	if ( op < GL_DOT_PRODUCT_REFLECT_CUBE_MAP_NV
		|| op > GL_DOT_PRODUCT_CONST_EYE_REFLECT_CUBE_MAP_NV
		|| bundleIndex >= 2 && (prevPrevOp = bundle[-2].nvTextureShader) != 0 && prevPrevOp->operation == GL_DOT_PRODUCT_NV ) {
		token = Com_ParseOnLine( data_p );
		if ( allowExpand ) {
			bundle->nvTextureShader->inputMapping = GL_UNSIGNED_IDENTITY_NV;
			if ( !_stricmp( token, "expand" ) ) {
				bundle->nvTextureShader->inputMapping = GL_EXPAND_NORMAL_NV;
				token = Com_ParseOnLine( data_p );
			}
		}
		if ( !_strnicmp( token, "tex", 3 ) && isdigit( token[3] ) && (texIndex = token[3], texIndex - 48 < bundleIndex) && !token[4] ) {
			bundle->nvTextureShader->textureSource = texIndex + 33936;
			return 1;
		} else {
			ri.Printf(
				PRINT_WARNING,
				"WARNING: input source to texture op in 'nvTexShader' in shader %s must be tex0%s\n",
				shader.name,
				va( " to tex%i", bundleIndex ) );
			return 0;
		}
	} else {
		ri.Printf( PRINT_WARNING, "WARNING: bundle %i (from 0) must use 'nvTexShader dot3' in shader %s\n", bundleIndex - 2, shader.name );
		return 0;
	}
}

int ParseNVTexShaderArgs( char **data_p, shaderStage_t *stage, int bundleIndex, int argCount, const int *argTypes ) {
	int i;
	int argType;

	if ( !MatchShaderTokenOnLine( data_p, "(", "nvTexShader function" ) )
		return 0;

	for ( i = 0; i < argCount; i++ ) {
		if ( i != 0 && !MatchShaderTokenOnLine( data_p, ",", "nvTexShader argument list" ) )
			return 0;

		argType = argTypes[i];
		switch ( argType ) {
			case 0:
				if ( !ParseNVTextureInput( bundleIndex, stage, data_p, 0 ) )
					return 0;
				break;
			case 1:
				if ( !ParseNVTextureInput( bundleIndex, stage, data_p, 1 ) )
					return 0;
				break;
			case 2:
			case 3:
			case 4:
			case 5:
				if ( !ParseNVCullParm( data_p, bundleIndex, stage, argType - 2 ) )
					return 0;
				break;
			case 6:
			case 7:
			case 8:
			case 9:
				if ( !ParseNVFloatParm( data_p, bundleIndex, stage, argType - 6 ) )
					return 0;
				break;
			default:
				break;
		}
	}

	return MatchShaderTokenOnLine( data_p, ")", "nvTexShader function" ) != 0;
}

int ParseNVTexShader( shaderStage_t *stage, char **data_p, int bundleIndex ) {
	nvTextureShader_t **shaderSlot;
	const char *token;

	if ( !g_bStageRequires[13] ) {
		ri.Printf( PRINT_WARNING, "WARNING: used nvTexShader without 'requires GL_NV_texture_shader' in shader '%s'\n", shader.name );
		return 0;
	}

	shaderSlot = &stage->bundle[bundleIndex].nvTextureShader;
	*shaderSlot = (nvTextureShader_t *)ri.Hunk_Alloc( sizeof( nvTextureShader_t ) );

	token = Com_ParseOnLine( data_p );
	if ( !token[0] ) {
		ri.Printf( PRINT_WARNING, "WARNING: missing arguments to nvTexShader in shader '%s'\n", shader.name );
		return 0;
	}

	if ( !_stricmp( token, "texture_2d" ) ) {
		(*shaderSlot)->operation = GL_TEXTURE_2D;
		return ParseNVTexShaderArgs( data_p, stage, bundleIndex, 0, 0 );
	}
	if ( !_stricmp( token, "texture_cube_map" ) ) {
		(*shaderSlot)->operation = GL_TEXTURE_CUBE_MAP_ARB;
		return ParseNVTexShaderArgs( data_p, stage, bundleIndex, 0, 0 );
	}
	if ( !_stricmp( token, "cull_fragment" ) ) {
		int args[4] = { 2, 3, 4, 5 };

		(*shaderSlot)->operation = GL_CULL_FRAGMENT_NV;
		return ParseNVTexShaderArgs( data_p, stage, bundleIndex, 4, args );
	}
	if ( !_stricmp( token, "pass_through" ) ) {
		(*shaderSlot)->operation = GL_PASS_THROUGH_NV;
		return ParseNVTexShaderArgs( data_p, stage, bundleIndex, 0, 0 );
	}
	if ( !_stricmp( token, "dependent_ar" ) ) {
		int args[1] = { 0 };

		(*shaderSlot)->operation = GL_DEPENDENT_AR_TEXTURE_2D_NV;
		return ParseNVTexShaderArgs( data_p, stage, bundleIndex, 1, args );
	}
	if ( !_stricmp( token, "dependent_gb" ) ) {
		int args[1] = { 0 };

		(*shaderSlot)->operation = GL_DEPENDENT_GB_TEXTURE_2D_NV;
		return ParseNVTexShaderArgs( data_p, stage, bundleIndex, 1, args );
	}
	if ( !_stricmp( token, "dot_product_2d_1of2" )
		|| !_stricmp( token, "dot_product_cube_map_1of3" )
		|| !_stricmp( token, "dot_product_cube_map_2of3" )
		|| !_stricmp( token, "dot_product_depth_replace_1of2" )
		|| !_stricmp( token, "dot_product_reflect_cube_map_const_eye_1of3" )
		|| !_stricmp( token, "dot_product_reflect_cube_map_const_eye_2of3" )
		|| !_stricmp( token, "dot_product_reflect_cube_map_eye_from_qs_1of3" )
		|| !_stricmp( token, "dot_product_reflect_cube_map_eye_from_qs_2of3" )
		|| !_stricmp( token, "dot_product_cube_map_and_reflect_cube_map_const_eye_1of3" )
		|| !_stricmp( token, "dot_product_cube_map_and_reflect_cube_map_eye_from_qs_1of3" ) ) {
		int args[1] = { 1 };

		(*shaderSlot)->operation = GL_DOT_PRODUCT_NV;
		return ParseNVTexShaderArgs( data_p, stage, bundleIndex, 1, args );
	}
	if ( !_stricmp( token, "dot_product_2d_2of2" ) ) {
		int args[1] = { 1 };

		(*shaderSlot)->operation = GL_DOT_PRODUCT_TEXTURE_2D_NV;
		return ParseNVTexShaderArgs( data_p, stage, bundleIndex, 1, args );
	}
	if ( !_stricmp( token, "dot_product_cube_map_3of3" ) ) {
		int args[1] = { 1 };

		(*shaderSlot)->operation = GL_DOT_PRODUCT_TEXTURE_CUBE_MAP_NV;
		return ParseNVTexShaderArgs( data_p, stage, bundleIndex, 1, args );
	}
	if ( !_stricmp( token, "dot_product_cube_map_and_reflect_cube_map_const_eye_2of3" )
		|| !_stricmp( token, "dot_product_cube_map_and_reflect_cube_map_eye_from_qs_2of3" ) ) {
		int args[1] = { 1 };

		(*shaderSlot)->operation = GL_DOT_PRODUCT_DIFFUSE_CUBE_MAP_NV;
		return ParseNVTexShaderArgs( data_p, stage, bundleIndex, 1, args );
	}
	if ( !_stricmp( token, "dot_product_reflect_cube_map_eye_from_qs_3of3" )
		|| !_stricmp( token, "dot_product_cube_map_and_reflect_cube_map_eye_from_qs_3of3" ) ) {
		int args[1] = { 1 };

		(*shaderSlot)->operation = GL_DOT_PRODUCT_REFLECT_CUBE_MAP_NV;
		return ParseNVTexShaderArgs( data_p, stage, bundleIndex, 1, args );
	}
	if ( !_stricmp( token, "dot_product_reflect_cube_map_const_eye_3of3" )
		|| !_stricmp( token, "dot_product_cube_map_and_reflect_cube_map_const_eye_3of3" ) ) {
		int args[4] = { 1, 6, 7, 8 };

		(*shaderSlot)->operation = GL_DOT_PRODUCT_CONST_EYE_REFLECT_CUBE_MAP_NV;
		return ParseNVTexShaderArgs( data_p, stage, bundleIndex, 4, args );
	} else {
		ri.Printf( PRINT_WARNING, "WARNING: unknown nvTexShader function '%s' in shader '%s'\n", token, shader.name );
		return 0;
	}
}

int ParseNVRC_ConstColor( int *outNotConst, char **data_p, float *constBase ) {
	char  *token;
	float *out;
	float value;
	int    index;
	int    component;

	*outNotConst = 0;
	token = Com_Parse( data_p );
	if ( !_stricmp( token, "const0" ) )
		index = 0;
	else if ( !_stricmp( token, "const1" ) )
		index = 1;
	else
		goto notConst;
	if ( !MatchShaderToken( data_p, "=", "nvRegCombiners const" )
		|| !MatchShaderToken( data_p, "(", "nvRegCombiners const" ) )
		goto failed;
	component = 0;
	for ( out = constBase + 4 * index; ; ++out ) {
		token = Com_Parse( data_p );
		value = atof( token );
		*out = value;
		if ( value == 0.0f && !isdigit( *token ) ) {
			ri.Printf( PRINT_WARNING, "WARNING: unexpected token '%s' in nvRegCombiners const in shader '%s'\n", token, shader.name );
			goto failed;
		}
		if ( component == 3 )
			break;
		if ( !MatchShaderToken( data_p, ",", "nvRegCombiners const" ) )
			goto failed;
		++component;
	}
	return MatchShaderToken( data_p, ")", "nvRegCombiners const" );
notConst:
	*outNotConst = 1;
	Com_UngetToken();
	goto failed;
failed:
	return 0;
}

int ParseNVRC_ConstColors( char **data_p, qboolean perCombiner, float *constBase ) {
	int notConst;

	while ( ParseNVRC_ConstColor( &notConst, data_p, constBase ) ) {
		if ( perCombiner && !g_bStageRequires[12] ) {
			ri.Printf(
				PRINT_WARNING,
				"WARNING: bundle uses per-combiner constants without 'requires GL_NV_register_combiners2' in shader '%s'\n",
				shader.name );
			return 0;
		}
	}
	return notConst;
}

int ParseNVRC_RegisterFromTable(
		int count,
		char *token,
		const tr_nvRegisterDef_t *table,
		int *outRegister,
		unsigned int *outComponent,
		unsigned int defaultComponent ) {
	unsigned int component;
	int index;

	for ( index = 0; index < count; index++ ) {
		if ( !_stricmp( table[index].token, token ) ) {
			*outRegister = table[index].glRegister;
			component = table[index].componentUsage;
			*outComponent = component;
			if ( !component )
				*outComponent = defaultComponent;
			return 1;
		}
	}
	return 0;
}

int ParseNVRC_ReadWriteRegister(
		char **data_p,
		int *outRegister,
		int *outOk,
		unsigned int *outComponent,
		unsigned int defaultComponent ) {
	static const tr_nvRegisterDef_t nvReadWriteRegisterDefinitions[32] = {
			{ "col0",        GL_PRIMARY_COLOR_NV, 0x0000 },
			{ "col0.a",      GL_PRIMARY_COLOR_NV, GL_ALPHA },
			{ "col0.rgb",    GL_PRIMARY_COLOR_NV, GL_RGB },
			{ "col0.b",      GL_PRIMARY_COLOR_NV, GL_BLUE },
			{ "col1",        GL_SECONDARY_COLOR_NV, 0x0000 },
			{ "col1.a",      GL_SECONDARY_COLOR_NV, GL_ALPHA },
			{ "col1.rgb",    GL_SECONDARY_COLOR_NV, GL_RGB },
			{ "col1.b",      GL_SECONDARY_COLOR_NV, GL_BLUE },
			{ "spare0",      GL_SPARE0_NV, 0x0000 },
			{ "spare0.a",    GL_SPARE0_NV, GL_ALPHA },
			{ "spare0.rgb",  GL_SPARE0_NV, GL_RGB },
			{ "spare0.b",    GL_SPARE0_NV, GL_BLUE },
			{ "spare1",      GL_SPARE1_NV, 0x0000 },
			{ "spare1.a",    GL_SPARE1_NV, GL_ALPHA },
			{ "spare1.rgb",  GL_SPARE1_NV, GL_RGB },
			{ "spare1.b",    GL_SPARE1_NV, GL_BLUE },
			{ "tex0",        GL_TEXTURE0_ARB, 0x0000 },
			{ "tex0.a",      GL_TEXTURE0_ARB, GL_ALPHA },
			{ "tex0.rgb",    GL_TEXTURE0_ARB, GL_RGB },
			{ "tex0.b",      GL_TEXTURE0_ARB, GL_BLUE },
			{ "tex1",        GL_TEXTURE1_ARB, 0x0000 },
			{ "tex1.a",      GL_TEXTURE1_ARB, GL_ALPHA },
			{ "tex1.rgb",    GL_TEXTURE1_ARB, GL_RGB },
			{ "tex1.b",      GL_TEXTURE1_ARB, GL_BLUE },
			{ "tex2",        GL_TEXTURE2_ARB, 0x0000 },
			{ "tex2.a",      GL_TEXTURE2_ARB, GL_ALPHA },
			{ "tex2.rgb",    GL_TEXTURE2_ARB, GL_RGB },
			{ "tex2.b",      GL_TEXTURE2_ARB, GL_BLUE },
			{ "tex3",        GL_TEXTURE3_ARB, 0x0000 },
			{ "tex3.a",      GL_TEXTURE3_ARB, GL_ALPHA },
			{ "tex3.rgb",    GL_TEXTURE3_ARB, GL_RGB },
			{ "tex3.b",      GL_TEXTURE3_ARB, GL_BLUE }
	};

	if ( parseInfo->ungetReady ) {
		parseInfo->ungetReady = qfalse;
		*data_p = parseInfo->backup_text;
		parseInfo->lines = parseInfo->backup_lines;
	}
	if ( ParseNVRC_RegisterFromTable( 32, Com_ParseExt( data_p, qtrue ), nvReadWriteRegisterDefinitions, outRegister, outComponent, defaultComponent ) ) {
		if ( *outRegister == GL_TEXTURE2_ARB ) {
			if ( !g_bStageRequires[0] && !g_bStageRequires[1] ) {
				ri.Printf( PRINT_WARNING, "WARNING: register combiner uses tex2 without suitable 'requires GL_MAX_TEXTURE_UNITS_ARB' in shader '%s'\n", shader.name );
				*outOk = 0;
				return 0;
			}
		} else if ( *outRegister == GL_TEXTURE3_ARB && !g_bStageRequires[1] ) {
			ri.Printf( PRINT_WARNING, "WARNING: register combiner uses tex3 without suitable 'requires GL_MAX_TEXTURE_UNITS_ARB' in shader '%s'\n", shader.name );
			*outOk = 0;
			return 0;
		}
		*outOk = 1;
		return 1;
	}
	Com_UngetToken();
	*outOk = 1;
	return 0;
}

int ParseNVRC_GeneralOutputRegister( char **data_p, int *outRegister, unsigned int expectComponent, int *outOk ) {
	char *token;
	unsigned int component;

	*outOk = 1;
	token = Com_Parse( data_p );
	if ( !_stricmp( token, "discard" ) ) {
		*outRegister = GL_DISCARD_NV;
		return 1;
	}
	Com_UngetToken();
	if ( ParseNVRC_ReadWriteRegister( data_p, outRegister, outOk, &component, expectComponent ) ) {
		if ( expectComponent == component )
			return 1;
		*outOk = 0;
		ri.Printf( PRINT_WARNING, "WARNING: output type must be %s in general combiner function in shader '%s'\n", shader.name );
	}
	return 0;
}

int ParseNVRC_ReadRegister( char **data_p, int *outRegister, unsigned int *outComponent, unsigned int defaultComponent ) {
	int ok;
	static const tr_nvRegisterDef_t nvReadOnlyRegisterDefinitions[20] = {
			{ "fog",         GL_FOG, 0x0000 },
			{ "fog.a",       GL_FOG, GL_ALPHA },
			{ "fog.rgb",     GL_FOG, GL_RGB },
			{ "fog.b",       GL_FOG, GL_BLUE },
			{ "zero",        GL_ZERO, 0x0000 },
			{ "zero.a",      GL_ZERO, GL_ALPHA },
			{ "zero.rgb",    GL_ZERO, GL_RGB },
			{ "zero.b",      GL_ZERO, GL_BLUE },
			{ "one",         GL_ONE, 0x0000 },
			{ "one.a",       GL_ONE, GL_ALPHA },
			{ "one.rgb",     GL_ONE, GL_RGB },
			{ "one.b",       GL_ONE, GL_BLUE },
			{ "const0",      GL_CONSTANT_COLOR0_NV, 0x0000 },
			{ "const0.a",    GL_CONSTANT_COLOR0_NV, GL_ALPHA },
			{ "const0.rgb",  GL_CONSTANT_COLOR0_NV, GL_RGB },
			{ "const0.b",    GL_CONSTANT_COLOR0_NV, GL_BLUE },
			{ "const1",      GL_CONSTANT_COLOR1_NV, 0x0000 },
			{ "const1.a",    GL_CONSTANT_COLOR1_NV, GL_ALPHA },
			{ "const1.rgb",  GL_CONSTANT_COLOR1_NV, GL_RGB },
			{ "const1.b",    GL_CONSTANT_COLOR1_NV, GL_BLUE }
	};


	if ( ParseNVRC_ReadWriteRegister( data_p, outRegister, &ok, outComponent, defaultComponent ) )
		return 1;
	if ( ok ) {
		if ( ParseNVRC_RegisterFromTable( 20, Com_Parse( data_p ), nvReadOnlyRegisterDefinitions, outRegister, outComponent, defaultComponent ) )
			return 1;
		ri.Printf( PRINT_WARNING, "WARNING: missing register in nvRegCombiners in shader '%s'\n", shader.name );
		Com_UngetToken();
	}
	return 0;
}

int ParseNVRC_FinalRegister( char **data_p, int *outRegister, unsigned int *outComponent, unsigned int component ) {
	char *token;

	if ( component == GL_RGB ) {
		token = Com_Parse( data_p );
		if ( !_stricmp( token, "final_product" ) ) {
			*outRegister = GL_E_TIMES_F_NV;
			*outComponent = GL_RGB;
			return 1;
		}
		if ( !_stricmp( token, "color_sum" ) ) {
			*outRegister = GL_SPARE0_PLUS_SECONDARY_COLOR_NV;
			*outComponent = GL_RGB;
			return 1;
		}
		Com_UngetToken();
	}
	return ParseNVRC_ReadRegister( data_p, outRegister, outComponent, component );
}

int ParseNVRC_GeneralMappedRegister( char **data_p, ShaderNVRegisterMapping *regMap, unsigned int component ) {
	char *token;
	int negate = 0;
	int expectParen = 1;
	int mapping;

	token = Com_Parse( data_p );
	if ( !strcmp( token, "-" ) ) {
		negate = 1;
		token = Com_Parse( data_p );
	}

	if ( !_stricmp( token, "expand" ) ) {
		regMap->inputMapping = ( negate != 0 ) + GL_EXPAND_NORMAL_NV;
	} else if ( !_stricmp( token, "half_bias" ) ) {
		regMap->inputMapping = ( negate != 0 ) + GL_HALF_BIAS_NORMAL_NV;
	} else if ( !_stricmp( token, "unsigned" ) ) {
		if ( negate ) {
			ri.Printf( PRINT_WARNING, "'-' not valid with 'unsigned' in nvRegCombiners in shader '%s'\n", shader.name );
			return 0;
		}
		regMap->inputMapping = GL_UNSIGNED_IDENTITY_NV;
	} else if ( !_stricmp( token, "unsigned_invert" ) ) {
		if ( negate ) {
			ri.Printf( PRINT_WARNING, "'-' not valid with 'unsigned_invert' in nvRegCombiners in shader '%s'\n", shader.name );
			return 0;
		}
		regMap->inputMapping = GL_UNSIGNED_INVERT_NV;
	} else {
		regMap->inputMapping = ( negate != 0 ) + GL_SIGNED_IDENTITY_NV;
		expectParen = 0;
		Com_UngetToken();
	}
	if ( expectParen && !MatchShaderToken( data_p, "(", "nvRegCombiners register mapping" ) )
		return 0;

	if ( !ParseNVRC_ReadRegister( data_p, &regMap->registerName, (unsigned int *)&regMap->componentUsage, component ) )
		return 0;
	if ( regMap->registerName == GL_FOG && regMap->componentUsage == GL_ALPHA ) {
		ri.Printf( PRINT_WARNING, "WARNING: tried to use non-existent fog.a in nvRegCombiners in shader '%s'\n", shader.name );
		return 0;
	}
	if ( expectParen && !MatchShaderToken( data_p, ")", "nvRegCombiners register mapping" ) )
		return 0;
	if ( regMap->registerName != GL_ONE )
		return 1;
	mapping = regMap->inputMapping;
	regMap->registerName = 0;
	switch ( mapping ) {
		case GL_HALF_BIAS_NEGATE_NV:
			regMap->inputMapping = GL_HALF_BIAS_NORMAL_NV;
			return 1;
		case GL_HALF_BIAS_NORMAL_NV:
			regMap->inputMapping = GL_HALF_BIAS_NEGATE_NV;
			return 1;
		case GL_UNSIGNED_IDENTITY_NV:
			regMap->inputMapping = GL_UNSIGNED_INVERT_NV;
			return 1;
		case GL_UNSIGNED_INVERT_NV:
			regMap->inputMapping = GL_UNSIGNED_IDENTITY_NV;
			return 1;
		case GL_EXPAND_NEGATE_NV:
		case GL_SIGNED_NEGATE_NV:
			regMap->inputMapping = GL_EXPAND_NORMAL_NV;
			return 1;
		case GL_EXPAND_NORMAL_NV:
		case GL_SIGNED_IDENTITY_NV:
			regMap->inputMapping = GL_EXPAND_NEGATE_NV;
			break;
		default:
			break;
	}
	return 1;
}

int ParseNVRC_FinalMappedRegister( char **data_p, ShaderNVRegisterMapping *regMap, unsigned int component ) {
	char *token;
	int expectParen;

	expectParen = 0;
	token = Com_Parse( data_p );
	if ( !_stricmp( token, "unsigned" ) ) {
		regMap->inputMapping = GL_UNSIGNED_IDENTITY_NV;
		expectParen = 1;
	} else if ( !_stricmp( token, "unsigned_invert" ) ) {
		regMap->inputMapping = GL_UNSIGNED_INVERT_NV;
		expectParen = 1;
	} else {
		regMap->inputMapping = GL_UNSIGNED_IDENTITY_NV;
		Com_UngetToken();
	}
	if ( expectParen && !MatchShaderToken( data_p, "(", "nvRegCombiners final combiner register mapping" ) )
		return 0;

	if ( !ParseNVRC_FinalRegister( data_p, &regMap->registerName, (unsigned int *)&regMap->componentUsage, component ) )
		return 0;
	if ( component == GL_ALPHA && regMap->componentUsage == GL_RGB ) {
		ri.Printf(
			PRINT_WARNING,
			"WARNING: alpha component of final combiner can only access alpha and blue in nvRegCombiners in shader '%s'\n",
			shader.name );
		return 0;
	}
	if ( expectParen && !MatchShaderToken( data_p, ")", "nvRegCombiners register mapping" ) )
		return 0;
	if ( regMap->registerName == GL_ONE ) {
		regMap->registerName = 0;
		switch ( regMap->inputMapping ) {
			case GL_UNSIGNED_IDENTITY_NV:
				regMap->inputMapping = GL_UNSIGNED_INVERT_NV;
				break;
			case GL_UNSIGNED_INVERT_NV:
				regMap->inputMapping = GL_UNSIGNED_IDENTITY_NV;
				break;
		}
	}
	return 1;
}

int ParseNVRC_SingleGeneralFunction( char **data_p, ShaderNVGeneralCombiner *combiner, unsigned int component, int funcIndex, int *outParsed ) {
	char *token;
	ShaderNVRegisterMapping *mapBase;

	if ( !ParseNVRC_GeneralOutputRegister( data_p, &combiner->output[funcIndex], component, outParsed ) )
		return 0;
	*outParsed = 0;
	if ( !MatchShaderToken( data_p, "=", "nvRegCombiners general combiner function" ) )
		return 0;
	mapBase = &combiner->input[2 * funcIndex];
	if ( !ParseNVRC_GeneralMappedRegister( data_p, mapBase, component ) )
		return 0;
	token = Com_Parse( data_p );
	if ( !strcmp( token, "." ) )
		combiner->flags[2 * funcIndex] = 1;
	else if ( !strcmp( token, "*" ) )
		combiner->flags[2 * funcIndex] = 0;
	else
		goto invalidOperator;
	if ( ParseNVRC_GeneralMappedRegister( data_p, mapBase + 1, component )
		&& MatchShaderToken( data_p, ";", "nvRegCombiners general combiner function" ) ) {
		*outParsed = 1;
		return 1;
	}
	return 0;
invalidOperator:
	ri.Printf( PRINT_WARNING, "WARNING: expected '.' or '*' operator in general combiner function in shader '%s'\n", shader.name );
	return 0;
}

int ParseNVRC_GeneralFunction( char **data_p, unsigned int component, ShaderNVGeneralCombiner *combiner ) {
	char *token;
	int parsed;

	if ( !ParseNVRC_SingleGeneralFunction( data_p, combiner, component, 0, &parsed ) ) {
		if ( parsed )
			ri.Printf( PRINT_WARNING, "WARNING: general combiner doesn't specify any function in shader '%s'\n", shader.name );
		return 0;
	}
	if ( !ParseNVRC_SingleGeneralFunction( data_p, combiner, component, 1, &parsed ) )
		return parsed;
	if ( combiner->flags[0] || combiner->flags[1] )
		return 1;
	if ( !ParseNVRC_GeneralOutputRegister( data_p, &combiner->output[2], component, &parsed ) )
		return parsed;
	if ( !MatchShaderToken( data_p, "=", "sum/mux function in nvRegCombiners" ) )
		return 0;
	token = Com_Parse( data_p );
	if ( !_stricmp( token, "sum" ) ) {
		combiner->flags[2] = 0;
	} else if ( !_stricmp( token, "mux" ) ) {
		combiner->flags[2] = 1;
	} else {
		ri.Printf( PRINT_WARNING, "WARNING: final function must be mux or sum in nvRegCombiners in shader '%s'\n", shader.name );
		return 0;
	}
	if ( MatchShaderToken( data_p, "(", "sum/mux function in nvRegCombiners" )
		&& MatchShaderToken( data_p, ")", "sum/mux function in nvRegCombiners" ) ) {
		return MatchShaderToken( data_p, ";", "sum/mux function in nvRegCombiners" ) != 0;
	}
	return 0;
}

int ParseNVRC_GeneralPortion( ShaderNVGeneralBlock *block, char **data_p, int *outParsed ) {
	char *token;
	ShaderNVGeneralCombiner *portion;
	int component;
	int result;

	*outParsed = 0;
	token = Com_Parse( data_p );
	if ( !_stricmp( token, "rgb" ) ) {
		portion = &block->portion[0];
		component = GL_RGB;
	} else if ( !_stricmp( token, "alpha" ) ) {
		portion = &block->portion[1];
		component = GL_ALPHA;
	} else {
		*outParsed = 1;
		Com_UngetToken();
		return 0;
	}
	if ( !MatchShaderToken( data_p, "{", "nvRegCombiners general combiner" ) )
		return 0;
	if ( !ParseNVRC_GeneralFunction( data_p, component, portion ) )
		return 0;
	token = Com_Parse( data_p );
	if ( !_stricmp( token, "bias_by_negative_one_half_scale_by_two" ) ) {
		portion->scale = GL_SCALE_BY_TWO_NV;
		portion->bias = GL_BIAS_BY_NEGATIVE_ONE_HALF_NV;
	} else if ( !_stricmp( token, "bias_by_negative_one_half" ) ) {
		portion->scale = 0;
		portion->bias = GL_BIAS_BY_NEGATIVE_ONE_HALF_NV;
	} else if ( !_stricmp( token, "scale_by_one_half" ) ) {
		portion->scale = GL_SCALE_BY_ONE_HALF_NV;
		portion->bias = 0;
	} else if ( !_stricmp( token, "scale_by_two" ) ) {
		portion->scale = GL_SCALE_BY_TWO_NV;
		portion->bias = 0;
	} else if ( !_stricmp( token, "scale_by_four" ) ) {
		portion->scale = GL_SCALE_BY_FOUR_NV;
		portion->bias = 0;
	} else {
		Com_UngetToken();
		result = MatchShaderToken( data_p, "}", "nvRegCombiners general combiner" );
		*outParsed = result;
		return result;
	}
	if ( !MatchShaderToken( data_p, "(", "nvRegCombiners general combiner scale-and-bias" ) )
		return 0;
	if ( !MatchShaderToken( data_p, ")", "nvRegCombiners general combiner scale-and-bias" ) )
		return 0;
	if ( !MatchShaderToken( data_p, ";", "nvRegCombiners general combiner scale-and-bias" ) )
		return 0;
	result = MatchShaderToken( data_p, "}", "nvRegCombiners general combiner" );
	*outParsed = result;
	return result;
}

int ParseNVRC_General( char **data_p, ShaderNVGeneralBlock *block ) {
	int parsed;

	if ( !ParseNVRC_ConstColors( data_p, qtrue, block->constants[0] ) )
		return 0;
	if ( !ParseNVRC_GeneralPortion( block, data_p, &parsed ) ) {
		if ( parsed )
			ri.Printf( PRINT_WARNING, "WARNING: general combiner doesn't specify alpha or rgb in shader '%s'\n", shader.name );
		return 0;
	}
	ParseNVRC_GeneralPortion( block, data_p, &parsed );
	if ( !parsed )
		return 0;
	return MatchShaderToken( data_p, "}", "nvRegCombiners general combiner" );
}

int ParseNVRC_FinalMulSum( char **data_p, ShaderNVFinalCombiner *finalBase ) {
	char *token;
	int haveProduct = 0;
	int haveClamp = 0;
	while ( 1 ) {
		token = Com_Parse( data_p );
		if ( !_stricmp( token, "final_product" ) ) {
			if ( haveProduct ) {
				ri.Printf( PRINT_WARNING, "WARNING: duplicate final_product in nvRegCombiners in shader '%s'\n", shader.name );
				return 0;
			}
			haveProduct = 1;
			if ( !ParseNVRC_FinalMappedRegister( data_p, &finalBase->input[4], GL_RGB ) )
				return 0;
			if ( !MatchShaderToken( data_p, "*", "nvRegCombiners final combiner final_product" ) )
				return 0;
			if ( !ParseNVRC_FinalMappedRegister( data_p, &finalBase->input[5], GL_RGB ) )
				return 0;
			if ( finalBase->input[4].componentUsage != GL_RGB || finalBase->input[5].componentUsage != GL_RGB ) {
				ri.Printf( PRINT_WARNING, "WARNING: final_product can only multiply rgb in nvRegCombiners in shader '%s'\n", shader.name );
				return 0;
			}
			if ( !MatchShaderToken( data_p, ";", "nvRegCombiners final combiner final_product" ) )
				return 0;
		} else if ( !_stricmp( token, "clamp_color_sum" ) ) {
			if ( haveClamp ) {
				ri.Printf( PRINT_WARNING, "WARNING: duplicate clamp_color_sum in nvRegCombiners in shader '%s'\n", shader.name );
				return 0;
			}
			haveClamp = 1;
			if ( !MatchShaderToken( data_p, "(", "nvRegCombiners final combiner clamp_color_sum" )
				|| !MatchShaderToken( data_p, ")", "nvRegCombiners final combiner clamp_color_sum" )
				|| !MatchShaderToken( data_p, ";", "nvRegCombiners final combiner clamp_color_sum" ) )
				return 0;
			finalBase->clampColorSum = 1;
		} else {
			Com_UngetToken();
			return 1;
		}
	}
}

int ParseNVRC_FinalLerp( char **data_p, ShaderNVRegisterMapping *args ) {
	if ( !MatchShaderToken( data_p, "(", "final rgb lerp function in nvRegCombiners" ) )
		return 0;
	if ( !ParseNVRC_FinalMappedRegister( data_p, &args[0], GL_RGB ) )
		return 0;
	if ( args[0].registerName == GL_E_TIMES_F_NV ) {
		ri.Printf(
			PRINT_WARNING,
			"Cannot use final_product as first argument to lerp in nvRegCombiners in shader '%s'\n",
			shader.name );
		return 0;
	}
	if ( !MatchShaderToken( data_p, ",", "final rgb lerp function in nvRegCombiners" )
		|| !ParseNVRC_FinalMappedRegister( data_p, &args[1], GL_RGB )
		|| !MatchShaderToken( data_p, ",", "final rgb lerp function in nvRegCombiners" )
		|| !ParseNVRC_FinalMappedRegister( data_p, &args[2], GL_RGB ) ) {
		return 0;
	}
	return MatchShaderToken( data_p, ")", "final rgb lerp function in nvRegCombiners" ) != 0;
}

int ParseNVRC_FinalRgbFunc( char **data_p, ShaderNVRegisterMapping *args ) {
	char *token;
	ShaderNVRegisterMapping reg[3];

	token = Com_Parse( data_p );
	if ( !_stricmp( token, "lerp" ) ) {
		if ( !ParseNVRC_FinalLerp( data_p, args ) )
			goto failed;
		goto parse_add;
	}

	Com_UngetToken();
	if ( !ParseNVRC_FinalMappedRegister( data_p, &reg[0], GL_RGB ) )
		goto failed;
	token = Com_Parse( data_p );
	if ( !strcmp( token, "+" ) ) {
		token = Com_Parse( data_p );
		if ( !_stricmp( token, "lerp" ) ) {
			args[3] = reg[0];
			if ( ParseNVRC_FinalLerp( data_p, args ) )
				return MatchShaderToken( data_p, ";", "final rgb function in nvRegCombiners" );
			goto failed;
		}
		Com_UngetToken();
		if ( !ParseNVRC_FinalMappedRegister( data_p, &reg[1], GL_RGB ) )
			goto failed;
		token = Com_Parse( data_p );
		if ( !strcmp( token, "*" ) ) {
			if ( !ParseNVRC_FinalMappedRegister( data_p, &reg[2], GL_RGB ) )
				goto failed;
			if ( reg[1].registerName == GL_E_TIMES_F_NV ) {
				if ( reg[2].registerName == GL_E_TIMES_F_NV ) {
					ri.Printf( PRINT_WARNING, "cannot multiply final_product by itself in nvRegcombiners in shader '%s'\n", shader.name );
					return 0;
				}
				args[0] = reg[2];
				args[1] = reg[1];
			} else {
				args[0] = reg[1];
				args[1] = reg[2];
			}
			args[2].registerName = 0;
			args[2].inputMapping = GL_UNSIGNED_IDENTITY_NV;
			args[2].componentUsage = GL_RGB;
			args[3] = reg[0];
			return MatchShaderToken( data_p, ";", "final rgb function in nvRegCombiners" );
		}
		if ( !strcmp( token, ";" ) ) {
			args[0].registerName = 0;
			args[0].inputMapping = GL_UNSIGNED_IDENTITY_NV;
			args[0].componentUsage = GL_RGB;
			args[1].registerName = 0;
			args[1].inputMapping = GL_UNSIGNED_IDENTITY_NV;
			args[1].componentUsage = GL_RGB;
			args[2] = reg[0];
			args[3] = reg[1];
			return 1;
		}
	} else {
		if ( !strcmp( token, "*" ) ) {
			if ( !ParseNVRC_FinalMappedRegister( data_p, &reg[2], GL_RGB ) )
				goto failed;
			if ( reg[0].registerName == GL_E_TIMES_F_NV ) {
				if ( reg[2].registerName == GL_E_TIMES_F_NV ) {
					ri.Printf( PRINT_WARNING, "cannot multiply final_product by itself in nvRegcombiners in shader '%s'\n", shader.name );
					return 0;
				}
				args[0] = reg[2];
				args[1] = reg[0];
			} else {
				args[0] = reg[0];
				args[1] = reg[2];
			}
			args[2].registerName = 0;
			args[2].inputMapping = GL_UNSIGNED_IDENTITY_NV;
			args[2].componentUsage = GL_RGB;
parse_add:
			token = Com_Parse( data_p );
			if ( !strcmp( token, "+" ) ) {
				if ( ParseNVRC_FinalMappedRegister( data_p, &args[3], GL_RGB ) )
					return MatchShaderToken( data_p, ";", "final rgb function in nvRegCombiners" );
				goto failed;
			}
			if ( !strcmp( token, ";" ) ) {
				args[3].registerName = 0;
				args[3].inputMapping = GL_UNSIGNED_IDENTITY_NV;
				args[3].componentUsage = GL_RGB;
				return 1;
			}
			goto unexpected;
		}
		if ( !strcmp( token, ";" ) ) {
			args[0].registerName = 0;
			args[0].inputMapping = GL_UNSIGNED_IDENTITY_NV;
			args[0].componentUsage = GL_RGB;
			args[1].registerName = 0;
			args[1].inputMapping = GL_UNSIGNED_IDENTITY_NV;
			args[1].componentUsage = GL_RGB;
			args[2].registerName = 0;
			args[2].inputMapping = GL_UNSIGNED_IDENTITY_NV;
			args[2].componentUsage = GL_RGB;
			args[3] = reg[0];
			return 1;
		}
	}

unexpected:
	ri.Printf( PRINT_WARNING, "unexpected token '%s' in final rgb function in nvRegCombiners in shader '%s'\n", token, shader.name );
	goto failed;

failed:
	return 0;
}

int ParseNVRC_FinalRgbAlpha( char **data_p, ShaderNVFinalCombiner *args ) {
	char *token;
	int haveRgb = 0;
	int haveAlpha = 0;
	while ( 1 ) {
		token = Com_Parse( data_p );
		if ( !strcmp( token, "}" ) )
			return 1;
		if ( !_stricmp( token, "out.rgb" ) ) {
			if ( haveRgb ) {
				ri.Printf( PRINT_WARNING, "WARNING: duplicate rgb in final stage in nvRegCombiners in shader '%s'\n", shader.name );
				return 0;
			}
			haveRgb = 1;
			if ( !MatchShaderToken( data_p, "=", "out.rgb in nvRegCombiners" ) )
				return 0;
			if ( !ParseNVRC_FinalRgbFunc( data_p, args->input ) )
				return 0;
		} else if ( !_stricmp( token, "out.a" ) ) {
			if ( haveAlpha ) {
				ri.Printf( PRINT_WARNING, "WARNING: duplicate alpha in final stage nvRegCombiners in shader '%s'\n", shader.name );
				return 0;
			}
			haveAlpha = 1;
			if ( !MatchShaderToken( data_p, "=", "out.a in nvRegCombiners" ) )
				return 0;
			if ( !ParseNVRC_FinalMappedRegister( data_p, &args->input[6], GL_ALPHA ) )
				return 0;
			if ( !MatchShaderToken( data_p, ";", "out.a in nvRegCombiners" ) )
				return 0;
		} else {
			ri.Printf( PRINT_WARNING, "WARNING: unexpected '%s' in final stage in nvRegCombiners in shader '%s'\n", token, shader.name );
			return 0;
		}
	}
}

int ParseNVRC_Final( char **data_p, ShaderNVFinalCombiner *args ) {
	if ( !ParseNVRC_FinalMulSum( data_p, args ) )
		return 0;
	return ParseNVRC_FinalRgbAlpha( data_p, args );
}

void ParseNVRC_ClearGeneralCombinerPortion( ShaderNVGeneralCombiner *portion, int component ) {
	int i;

	for ( i = 0; i < 4; i++ ) {
		portion->input[i].registerName = 0;
		portion->input[i].inputMapping = GL_UNSIGNED_IDENTITY_NV;
		portion->input[i].componentUsage = component;
	}
	portion->output[0] = GL_DISCARD_NV;
	portion->output[1] = GL_DISCARD_NV;
	portion->output[2] = GL_DISCARD_NV;
	portion->scale = 0;
	portion->bias = 0;
	portion->flags[0] = 0;
	portion->flags[1] = 0;
	portion->flags[2] = 0;
}

int ParseNVRegCombiners( shaderStage_t *stage, char **data_p ) {
	char *token;
	int i;
	int notConst;
	int dupIndex;
	void *hunk;
	ShaderNVCombinerState state;


	if ( !g_bStageRequires[11] && !g_bStageRequires[12] ) {
		ri.Printf(
			PRINT_WARNING,
			"WARNING: stage uses nvRegCombiners without 'requires GL_NV_register_combiners(2)' in shader '%s'\n",
			shader.name );
		return 0;
	}

	if ( !MatchShaderToken( data_p, "{", "nvRegCombiners" ) )
		return 0;


	for ( i = 0; i < 8; i++ ) {
		ParseNVRC_ClearGeneralCombinerPortion( &state.general[i].portion[0], 6407 );
		ParseNVRC_ClearGeneralCombinerPortion( &state.general[i].portion[1], 6406 );
	}

	for ( i = 0; i < 7; i++ ) {
		state.final.input[i].registerName = 0;
		state.final.input[i].inputMapping = GL_UNSIGNED_IDENTITY_NV;
		state.final.input[i].componentUsage = GL_RGB;
	}
	state.final.input[6].componentUsage = GL_ALPHA;
	state.final.clampColorSum = 0;

	memset( state.constants, 0, sizeof( state.constants ) );
	while ( ParseNVRC_ConstColor( &notConst, data_p, state.constants[0] ) )
		;
	if ( !notConst )
		return 0;


	memcpy( state.general[0].constants, state.constants, sizeof( state.constants ) );
	memcpy( state.general[1].constants, state.constants, sizeof( state.constants ) );
	memcpy( state.general[2].constants, state.constants, sizeof( state.constants ) );
	memcpy( state.general[3].constants, state.constants, sizeof( state.constants ) );
	memcpy( state.general[4].constants, state.constants, sizeof( state.constants ) );
	memcpy( state.general[5].constants, state.constants, sizeof( state.constants ) );
	memcpy( state.general[6].constants, state.constants, sizeof( state.constants ) );
	memcpy( state.general[7].constants, state.constants, sizeof( state.constants ) );

	for ( state.numCombiners = 0; ; ++state.numCombiners ) {
		token = Com_Parse( data_p );
		if ( strcmp( token, "{" ) )
			break;
		if ( state.numCombiners == 2 ) {
			if ( !g_bStageRequires[12] ) {
				ri.Printf(
					state.numCombiners,
					"WARNING: stage uses more that 2 general combiners without 'requires GL_NV_register_combiners2' in shader '%s'\n",
					shader.name );
				return 0;
			}
		} else if ( state.numCombiners == 8 ) {
			ri.Printf( PRINT_WARNING, "WARNING: stage uses more that %i general combiners in shader '%s'\n", 8, shader.name );
			return 0;
		}
		if ( !ParseNVRC_General( data_p, &state.general[state.numCombiners] ) )
			return 0;
	}
	Com_UngetToken();

	if ( !ParseNVRC_Final( data_p, &state.final ) )
		return 0;


	state.perCombinerConstants = 0;
	for ( dupIndex = 0; dupIndex < state.numCombiners; ++dupIndex ) {
		if ( memcmp( state.constants, state.general[dupIndex].constants, sizeof( state.constants ) ) ) {
			state.perCombinerConstants = 1;
			break;
		}
	}

	hunk = (void *)ri.Hunk_Alloc( sizeof( state ) );
	stage->registerCombiners = hunk;
	memcpy( hunk, &state, sizeof( state ) );
	return 1;
}

int ParseATIFS_ConstReg( char **data_p ) {
	char *token;
	char digit;

	token = Com_Parse( data_p );
	if ( !_strnicmp( token, "const", 5 ) ) {
		digit = token[5];
		if ( digit >= '0' && digit <= '8' && !token[6] )
			return digit + 35089;
	}
	Com_UngetToken();
	return 0;
}

int ParseATIFS_Reg( char **data_p ) {
	char *token;
	char digit;

	token = Com_Parse( data_p );
	if ( *token == 'r' || *token == 'R' ) {
		digit = token[1];
		if ( digit >= '0' && digit < '6' && !token[2] )
			return digit + 35057;
	}
	Com_UngetToken();
	return 0;
}

int ParseATIFS_TexCoord( char **data_p ) {
	char *token;
	char digit;

	token = Com_Parse( data_p );
	if ( !_strnicmp( token, "tc", 2 ) ) {
		digit = token[2];
		if ( digit >= '0' && digit < '8' && !token[3] )
			return digit + 33936;
	}
	Com_UngetToken();
	return 0;
}

typedef struct { float value[4]; qboolean defined; } ShaderATIConstantDefinition;
int ParseATIFS_ConstDefs( char **data_p, ShaderATIConstantDefinition *constants ) {
	unsigned int reg;
	reg = ParseATIFS_ConstReg( data_p );
	if ( !reg )
		return 1;
	{
		int i;
		ShaderATIConstantDefinition *definition;
		float *comp;
		char *token;
		float value;
		const char *expected;

		if ( !MatchShaderToken( data_p, "=", "atiFragmentShader constant definitions" )
			|| !MatchShaderToken( data_p, "(", "atiFragmentShader constant definitions" ) ) {
			goto failed;
		}
		i = 0;
		definition = &constants[reg - 0x8941];
		comp = definition->value;
		for ( ; i < 4; ++i, ++comp ) {
			token = Com_Parse( data_p );
			value = atof( token );
			*comp = value;
			if ( ( value == 0.0f && *token != '0' && *token != '.' )
				|| value < 0.0f
				|| value > 1.0f ) {
				ri.Printf(
					PRINT_WARNING,
					"WARNING: expected a number from 0 to 1, found '%s' instead in atiFragmentShader constant in shader %s\n",
					token,
					shader.name );
				goto failed;
			}
			expected = ",";
			if ( i >= 3 )
				expected = ")";
			if ( !MatchShaderToken( data_p, expected, "atiFragmentShader constant definitions" ) )
				goto failed;
		}
		if ( !MatchShaderToken( data_p, ";", "atiFragmentShader constant definitions" ) )
			goto failed;
		definition->defined = qtrue;
		return 1;
failed:
		return 0;
	}
}

typedef struct { qboolean sampleTexture; unsigned int source; unsigned int swizzle; } ShaderATIRoutingInstruction;
int ParseATIFS_TexReads( char **data_p, ShaderATIRoutingInstruction *routeInstructions, int phaseIndex ) {
	int regEnum;
	int regIndex;
	ShaderATIRoutingInstruction *entry;
	char *token;
	char *routeToken;
	int source;
	int outerIdx;
	int innerIdx;
	com_parse_mark_t mark;

	mark.lines = parseInfo->lines;
	mark.text = *data_p;
	mark.ungetToken = parseInfo->ungetReady;
	mark.backup_lines = parseInfo->backup_lines;
	mark.backup_text = parseInfo->backup_text;
	while ( ( regEnum = ParseATIFS_Reg( data_p ) ) != 0 ) {
		regIndex = regEnum - 35105;
		token = Com_Parse( data_p );
		if ( *token != '=' || token[1] ) {
			Com_ParseReturnToMark( data_p, &mark );
			break;
		}
		routeToken = Com_Parse( data_p );
		if ( !_stricmp( routeToken, "copy" ) ) {
			entry = &routeInstructions[regIndex];
			entry->sampleTexture = 0;
			entry->swizzle = GL_SWIZZLE_STR_ATI;
		} else if ( !_stricmp( routeToken, "copy_dr" ) ) {
			entry = &routeInstructions[regIndex];
			entry->sampleTexture = 0;
			entry->swizzle = GL_SWIZZLE_STR_DR_ATI;
		} else if ( !_stricmp( routeToken, "tex" ) ) {
			entry = &routeInstructions[regIndex];
			entry->swizzle = GL_SWIZZLE_STR_ATI;
			entry->sampleTexture = 1;
		} else if ( !_stricmp( routeToken, "tex_dr" ) ) {
			entry = &routeInstructions[regIndex];
			entry->swizzle = GL_SWIZZLE_STR_DR_ATI;
			entry->sampleTexture = 1;
		} else if ( !_stricmp( routeToken, "copy_stq" ) ) {
			entry = &routeInstructions[regIndex];
			entry->sampleTexture = 0;
			entry->swizzle = GL_SWIZZLE_STQ_ATI;
		} else if ( !_stricmp( routeToken, "copy_stq_dq" ) ) {
			entry = &routeInstructions[regIndex];
			entry->sampleTexture = 0;
			entry->swizzle = GL_SWIZZLE_STQ_DQ_ATI;
		} else if ( !_stricmp( routeToken, "tex_stq" ) ) {
			entry = &routeInstructions[regIndex];
			entry->swizzle = GL_SWIZZLE_STQ_ATI;
			entry->sampleTexture = 1;
		} else if ( !_stricmp( routeToken, "tex_stq_dq" ) ) {
			entry = &routeInstructions[regIndex];
			entry->sampleTexture = 1;
			entry->swizzle = GL_SWIZZLE_STQ_DQ_ATI;
		} else {
			Com_ParseReturnToMark( data_p, &mark );
			break;
		}
		if ( entry->source ) {
			ri.Printf(
				PRINT_WARNING,
				"WARNING: already encountered a routing instruction for r%i in atiFragmentShader in shader '%s'\n",
				regIndex,
				shader.name );
			return 0;
		}
		if ( !MatchShaderToken( data_p, "(", "routing instruction of atiFragmentShader" ) )
			return 0;
		source = ParseATIFS_TexCoord( data_p );
		if ( !source ) {
			source = ParseATIFS_Reg( data_p );
			if ( !source ) {
				token = Com_Parse( data_p );
				ri.Printf(
					PRINT_WARNING,
					"WARNING: expected r# or tc# instead of '%s' in routing instruction of atiFragmentShader in shader '%s'\n",
					token,
					shader.name );
				return 0;
			}

			if ( entry->swizzle == GL_SWIZZLE_STQ_ATI || entry->swizzle == GL_SWIZZLE_STQ_DQ_ATI ) {
				ri.Printf(
					PRINT_WARNING,
					"WARNING: cannot use _stq forms with r# in routing instruction of atiFragmentShader in shader '%s'\n",
					routeToken,
					shader.name );
				return 0;
			}
			if ( !phaseIndex ) {
				ri.Printf(
					PRINT_WARNING,
					"WARNING: cannot use r# in routing instruction of first phase of atiFragmentShader in shader '%s'\n",
					routeToken,
					shader.name );
				return 0;
			}
		}
		entry->source = source;
		if ( !MatchShaderToken( data_p, ")", "routing instruction of atiFragmentShader" )
			|| !MatchShaderToken( data_p, ";", "routing instruction of atiFragmentShader" ) ) {
			return 0;
		}
		Com_ParseSetMark( &mark, data_p );
	}

	for ( outerIdx = 0; outerIdx < 6; ++outerIdx ) {
		if ( !routeInstructions[outerIdx].source )
			continue;
		for ( innerIdx = 0; innerIdx < outerIdx; ++innerIdx ) {
			if ( routeInstructions[innerIdx].source
				&& routeInstructions[outerIdx].source == routeInstructions[innerIdx].source
				&& routeInstructions[outerIdx].swizzle != routeInstructions[innerIdx].swizzle
				&& routeInstructions[outerIdx].source >= 0x84C0
				&& routeInstructions[outerIdx].source <= 0x84C8 ) {
				ri.Printf(
					PRINT_WARNING,
					"WARNING: cannot use tc%c with different instruction suffixes (such as _stq and _stq_dq) in atiFragmentShader in shader '%s'\n",
					routeInstructions[outerIdx].source - 33936,
					shader.name );
				return 0;
			}
		}
	}
	return 1;
}

void ParseATIFS_DestReg(
		char **data_p,
		int *reg,
		int *colorMask,
		int *writeColor,
		int *writeAlpha ) {
	char *token;
	char digit;
	char comp;

	*reg = 0;
	*colorMask = 0;
	*writeColor = 0;
	*writeAlpha = 0;
	token = Com_Parse( data_p );
	if ( *token == 'r' || *token == 'R' ) {
		digit = token[1];
		if ( digit >= '0' && digit < '6' ) {
			*reg = digit + 35057;
			if ( !token[2] ) {
				/* "rN" -> whole register, color write */
				*colorMask = 0;
				*writeColor = 1;
				return;
			}
			if ( token[2] == '.' ) {
				if ( !token[4] ) {
					/* "rN.X" -> single component */
					comp = token[3];
					if ( comp == 'r' || comp == 'R' ) {
						*colorMask = GL_RED_BIT_ATI;
						*writeColor = 1;
						return;
					}
					if ( comp == 'g' || comp == 'G' ) {
						*colorMask = GL_GREEN_BIT_ATI;
						*writeColor = 1;
						return;
					}
					if ( comp == 'b' || comp == 'B' ) {
						*colorMask = GL_BLUE_BIT_ATI;
						*writeColor = 1;
						return;
					}
					if ( comp == 'a' || comp == 'A' ) {
						*colorMask = 0;
						*writeAlpha = 1;
						return;
					}
				} else if ( ( token[4] == 'a' || token[4] == 'A' ) && !token[5] ) {
					/* "rN.Xa" -> single color component plus alpha */
					*writeAlpha = 1;
					comp = token[3];
					if ( comp == 'r' || comp == 'R' ) {
						*colorMask = GL_RED_BIT_ATI;
						*writeColor = 1;
						return;
					}
					if ( comp == 'g' || comp == 'G' ) {
						*colorMask = GL_GREEN_BIT_ATI;
						*writeColor = 1;
						return;
					}
					if ( comp == 'b' || comp == 'B' ) {
						*colorMask = GL_BLUE_BIT_ATI;
						*writeColor = 1;
						return;
					}
				} else {
					/* "rN.rgb" / "rN.rgba" */
					if ( !_stricmp( token + 3, "rgba" ) ) {
						*colorMask = GL_RGB;
						*writeColor = 1;
						*writeAlpha = 1;
						return;
					}
					if ( !_stricmp( token + 3, "rgb" ) ) {
						*colorMask = GL_RGB;
						*writeColor = 1;
						return;
					}
				}
			}
		}
	}
	Com_UngetToken();
}

int ParseATIFS_ArgReg( char **data_p, int *outArg ) {
	char *token;
	char digit;
	int nameLen;
	char suffix;
	char *swizzle;
	char swz;

	token = Com_Parse( data_p );
	if ( *token == 'r' || *token == 'R' ) {
		digit = token[1];
		if ( digit < '0' || digit > '6' )
			goto badArg;
		*outArg = digit + 35057;
		nameLen = 2;
	} else if ( !_strnicmp( token, "const", 5 ) ) {
		digit = token[5];
		if ( digit < '0' || digit > '8' )
			goto badArg;
		*outArg = digit + 35089;
		nameLen = 6;
	} else if ( !_strnicmp( token, "col0", 4 ) ) {
		*outArg = GL_PRIMARY_COLOR_ARB;
		nameLen = 4;
	} else if ( !_strnicmp( token, "col1", 4 ) ) {
		*outArg = GL_SECONDARY_INTERPOLATOR_ATI;
		nameLen = 4;
	} else {
		goto badArg;
	}
	suffix = token[nameLen];
	if ( !suffix )
		return 1;
	if ( suffix != '.' )
		goto badArg;
	swizzle = &token[nameLen + 1];
	if ( !swizzle[1] ) {
		swz = *swizzle;
		if ( swz == 'r' || swz == 'R' ) {
			outArg[1] = GL_RED;
			return 1;
		}
		if ( swz == 'g' || swz == 'G' ) {
			outArg[1] = GL_GREEN;
			return 1;
		}
		if ( swz == 'b' || swz == 'B' ) {
			outArg[1] = GL_BLUE;
			return 1;
		}
		if ( swz == 'a' || swz == 'A' ) {
			outArg[1] = GL_ALPHA;
			return 1;
		}
	}
	ri.Printf(
		PRINT_WARNING,
		"WARNING: expected .r, .g, .b or .a instead of '.%s' in function argument in atiFragmentShader in shader '%s'\n",
		swizzle,
		shader.name );
	return 0;

badArg:
	ri.Printf(
		PRINT_WARNING,
		"WARNING: expected r#, const#, col0 or col1 instead of '%s' in function argument in atiFragmentShader in shader '%s'\n",
		token,
		shader.name );
	return 0;
}

typedef struct { unsigned int registerName; unsigned int swizzle; unsigned int modifier; } ShaderATIFragmentArgument;
int ParseATIFS_FunctionArgs( char **data_p, ShaderATIFragmentArgument *fragArgs, int argCount, int *outUsesInterpolator ) {
	int argIndex;
	ShaderATIFragmentArgument *arg;
	char *firstTok;
	char *tok;
	const char *delim;

	for ( argIndex = 0; argIndex < argCount; ++argIndex ) {
		firstTok = Com_Parse( data_p );
		if ( !strcmp( firstTok, "-" ) ) {
			tok = Com_Parse( data_p );
			if ( !strcmp( tok, "2" ) ) {
				tok = Com_Parse( data_p );
				if ( !strcmp( tok, "*" ) ) {
					arg = &fragArgs[argIndex];
					if ( !ParseATIFS_ArgReg( data_p, (int *)arg ) )
						return 0;
					arg = &fragArgs[argIndex];
					arg->modifier = 5;
				} else {
					Com_UngetToken();
					arg = &fragArgs[argIndex];
					arg->modifier = 5;
					arg = &fragArgs[argIndex];
					arg->registerName = GL_ONE;
				}
			} else if ( !strcmp( tok, "0.5" ) || !strcmp( tok, ".5" ) ) {
				arg = &fragArgs[argIndex];
				arg->registerName = 0;
				arg = &fragArgs[argIndex];
				arg->modifier = 8;
			} else if ( !strcmp( tok, "1" ) ) {
				arg = &fragArgs[argIndex];
				arg->modifier = 4;
				arg = &fragArgs[argIndex];
				arg->registerName = GL_ONE;
			} else {
				Com_UngetToken();
				arg = &fragArgs[argIndex];
				if ( !ParseATIFS_ArgReg( data_p, (int *)arg ) )
					return 0;
				tok = Com_Parse( data_p );
				if ( !strcmp( tok, "*" ) ) {
					tok = Com_Parse( data_p );
					if ( strcmp( tok, "2" ) ) {
						ri.Printf(
							PRINT_WARNING,
							"WARNING: expected 2 instead of '%s' in function argument in atiFragmentShader in shader '%s'\n",
							tok,
							shader.name );
						return 0;
					}
					arg = &fragArgs[argIndex];
					arg->modifier = 5;
				} else {
					Com_UngetToken();
					arg = &fragArgs[argIndex];
					arg->modifier = 4;
				}
			}
		} else if ( !strcmp( firstTok, "2" ) ) {
			tok = Com_Parse( data_p );
			if ( !strcmp( tok, "*" ) ) {
				arg = &fragArgs[argIndex];
				if ( !ParseATIFS_ArgReg( data_p, (int *)arg ) )
					return 0;
				tok = Com_Parse( data_p );
				if ( !strcmp( tok, "-" ) ) {
					tok = Com_Parse( data_p );
					if ( !strcmp( tok, "1" ) ) {
						arg = &fragArgs[argIndex];
						arg->modifier = 9;
					} else {
						if ( strcmp( tok, "2" ) ) {
							ri.Printf(
								PRINT_WARNING,
								"WARNING: expected N to be 1 or 2 instead of '%s' in 2 * arg - N in atiFragmentShader in shader '%s'\n",
								tok,
								shader.name );
							return 0;
						}
						arg = &fragArgs[argIndex];
						arg->modifier = 3;
					}
				} else {
					Com_UngetToken();
					arg = &fragArgs[argIndex];
					arg->modifier = 1;
				}
			} else if ( !strcmp( tok, "-" ) ) {
				tok = Com_Parse( data_p );
				if ( !strcmp( tok, "2" ) ) {
					if ( !MatchShaderToken( data_p, "*", "2 - 2 * arg in fragment argument in atiFragmentShader" ) )
						return 0;
					arg = &fragArgs[argIndex];
					if ( !ParseATIFS_ArgReg( data_p, (int *)arg ) )
						return 0;
					arg = &fragArgs[argIndex];
					arg->modifier = 3;
				} else {
					Com_UngetToken();
					arg = &fragArgs[argIndex];
					if ( !ParseATIFS_ArgReg( data_p, (int *)arg )
						|| !MatchShaderToken( data_p, "*", "2 - arg * 2 in fragment argument in atiFragmentShader" )
						|| !MatchShaderToken( data_p, "2", "2 - arg * 2 in fragment argument in atiFragmentShader" ) ) {
						return 0;
					}
					arg = &fragArgs[argIndex];
					arg->modifier = 3;
				}
			} else {
				arg = &fragArgs[argIndex];
				arg->modifier = 1;
				arg = &fragArgs[argIndex];
				arg->registerName = GL_ONE;
			}
		} else if ( !strcmp( firstTok, "1" ) ) {
			tok = Com_Parse( data_p );
			if ( !strcmp( tok, "-" ) ) {
				tok = Com_Parse( data_p );
				if ( !strcmp( tok, "2" ) ) {
					if ( !MatchShaderToken( data_p, "*", "1 - 2 * arg in fragment argument in atiFragmentShader" ) )
						return 0;
					arg = &fragArgs[argIndex];
					if ( !ParseATIFS_ArgReg( data_p, (int *)arg ) )
						return 0;
					arg = &fragArgs[argIndex];
					arg->modifier = 7;
				} else {
					arg = &fragArgs[argIndex];
					if ( !ParseATIFS_ArgReg( data_p, (int *)arg ) )
						return 0;
					tok = Com_Parse( data_p );
					if ( !strcmp( tok, "*" ) ) {
						if ( !MatchShaderToken( data_p, "2", "1 - arg * 2 in fragment argument in atiFragmentShader" ) )
							return 0;
						arg = &fragArgs[argIndex];
						arg->modifier = 7;
					} else {
						Com_UngetToken();
						arg = &fragArgs[argIndex];
						arg->modifier = 2;
					}
				}
			} else {
				Com_UngetToken();
				arg = &fragArgs[argIndex];
				arg->registerName = GL_ONE;
			}
		} else if ( !strcmp( firstTok, ".5" ) || !strcmp( firstTok, "0.5" ) ) {
			tok = Com_Parse( data_p );
			if ( !strcmp( tok, "-" ) ) {
				arg = &fragArgs[argIndex];
				if ( !ParseATIFS_ArgReg( data_p, (int *)arg ) )
					return 0;
				arg = &fragArgs[argIndex];
				arg->modifier = 12;
			} else {
				Com_UngetToken();
				arg = &fragArgs[argIndex];
				arg->modifier = 8;
				arg = &fragArgs[argIndex];
				arg->registerName = GL_ONE;
			}
		} else if ( !strcmp( firstTok, "0" ) ) {
			arg = &fragArgs[argIndex];
			arg->registerName = 0;
		} else {
			Com_UngetToken();
			arg = &fragArgs[argIndex];
			if ( !ParseATIFS_ArgReg( data_p, (int *)arg ) )
				return 0;
			tok = Com_Parse( data_p );
			if ( !strcmp( tok, "-" ) ) {
				tok = Com_Parse( data_p );
				if ( !strcmp( tok, "0.5" ) || !strcmp( tok, ".5" ) ) {
					arg = &fragArgs[argIndex];
					arg->modifier = 8;
				} else {
					if ( strcmp( tok, "1" ) ) {
						ri.Printf(
							PRINT_WARNING,
							"WARNING: expected N to be 1 or .5 instead of '%s' in arg - N in atiFragmentShader in shader '%s'\n",
							tok,
							shader.name );
						return 0;
					}
					arg = &fragArgs[argIndex];
					arg->modifier = 6;
				}
			} else if ( !strcmp( tok, "*" ) ) {
				if ( !MatchShaderToken( data_p, "2", "arg * 2 in function argument in atiFragmentShader" ) )
					return 0;
				tok = Com_Parse( data_p );
				if ( !strcmp( tok, "-" ) ) {
					tok = Com_Parse( data_p );
					if ( !strcmp( tok, "1" ) ) {
						arg = &fragArgs[argIndex];
						arg->modifier = 9;
					} else if ( !strcmp( tok, "2" ) ) {
						arg = &fragArgs[argIndex];
						arg->modifier = 3;
					} else {
						ri.Printf(
							PRINT_WARNING,
							"WARNING: expected N to be 1 or 2 instead of '%s' in arg * 2 - N in atiFragmentShader in shader '%s'\n",
							tok,
							shader.name );
						return 0;
					}
				} else {
					Com_UngetToken();
					arg = &fragArgs[argIndex];
					arg->modifier = 1;
				}
			} else {
				Com_UngetToken();
			}
		}

		delim = ")";
		if ( argIndex != argCount - 1 )
			delim = ",";
		if ( !MatchShaderToken( data_p, delim, "instruction argument list in atiFragmentShader" ) )
			return 0;
		arg = &fragArgs[argIndex];
		if ( arg->registerName == GL_PRIMARY_COLOR_ARB || arg->registerName == GL_SECONDARY_INTERPOLATOR_ATI )
			*outUsesInterpolator = 1;
	}
	return 1;
}

typedef struct { unsigned int operation; unsigned int destination; int colorMask; unsigned int destinationModifier; ShaderATIFragmentArgument argument[3]; } ShaderATIFragmentInstruction;
int ParseATIFS_FragOps( char **data_p, ShaderATIFragmentInstruction *fragInstructions, int phaseIndex, int *outUsesInterpolator ) {
	int destReg;
	int writeColor;
	int colorMask;
	int writeAlpha;
	int numOps;
	int prevWriteColor;
	int mergeAlpha;
	int clampFlag;
	int prescale;
	int scaleMod;
	int op;
	int argCount;
	int isMultiply;
	char *opTok;
	char *scaleTok;
	char *numTok;
	com_parse_mark_t mark;

	prevWriteColor = 0;
	mergeAlpha = 0;
	numOps = 0;
	while ( 1 ) {
		Com_ParseSetMark( &mark, data_p );
		ParseATIFS_DestReg( data_p, &destReg, &colorMask, &writeColor, &writeAlpha );
		if ( !destReg )
			return 1;
		if ( !MatchShaderToken( data_p, "=", "fragment instruction of atiFragmentShader" ) )
			return 0;
		scaleMod = 0;
		opTok = Com_Parse( data_p );
		if ( !_stricmp( opTok, "clamp" ) ) {
			clampFlag = 1;
			if ( !MatchShaderToken( data_p, "(", "clamp fragment instruction of atiFragmentShader" ) )
				return 0;
			opTok = Com_Parse( data_p );
		} else {
			clampFlag = 0;
		}

		prescale = 0;
		if ( !opTok[1] && ( *opTok == '2' || *opTok == '4' || *opTok == '8' ) ) {
			if ( *opTok == '2' )
				scaleMod = 1;
			else if ( *opTok == '4' )
				scaleMod = 2;
			else
				scaleMod = 4;
			prescale = 1;
			if ( !MatchShaderToken( data_p, "*", "prescaled fragment instruction of atiFragmentShader" ) )
				return 0;
			opTok = Com_Parse( data_p );
		}
		if ( !_stricmp( opTok, "mov" ) ) {
			op = GL_MOV_ATI;
			argCount = 1;
		} else if ( !_stricmp( opTok, "add" ) ) {
			op = GL_ADD_ATI;
			argCount = 2;
		} else if ( !_stricmp( opTok, "sub" ) ) {
			op = GL_SUB_ATI;
			argCount = 2;
		} else if ( !_stricmp( opTok, "mul" ) ) {
			op = GL_MUL_ATI;
			argCount = 2;
		} else if ( !_stricmp( opTok, "dot3" ) ) {
			if ( !writeColor ) {
				ri.Printf( PRINT_WARNING, "WARNING: dot3 cannot write only alpha in atiTexShader in shader '%s'\n", shader.name );
				return 0;
			}
			op = GL_DOT3_ATI;
			argCount = 2;
		} else if ( !_stricmp( opTok, "dot4" ) ) {
			if ( !writeColor ) {
				ri.Printf( PRINT_WARNING, "WARNING: dot4 cannot write only alpha in atiTexShader in shader '%s'\n", shader.name );
				return 0;
			}
			op = GL_DOT4_ATI;
			argCount = 2;
		} else if ( !_stricmp( opTok, "mad" ) ) {
			op = GL_MAD_ATI;
			argCount = 3;
		} else if ( !_stricmp( opTok, "lerp" ) ) {
			op = GL_LERP_ATI;
			argCount = 3;
		} else if ( !_stricmp( opTok, "cnd" ) ) {
			op = GL_CND_ATI;
			argCount = 3;
		} else if ( !_stricmp( opTok, "cnd0" ) ) {
			op = GL_CND0_ATI;
			argCount = 3;
		} else if ( !_stricmp( opTok, "dot2_add" ) ) {
			if ( !writeColor ) {
				ri.Printf( PRINT_WARNING, "WARNING: dot2_add cannot write only alpha in atiTexShader in shader '%s'\n", shader.name );
				return 0;
			}
			op = GL_DOT2_ADD_ATI;
			argCount = 3;
		} else {
			if ( !clampFlag && !prescale && !colorMask ) {
				Com_ParseReturnToMark( data_p, &mark );
				return 1;
			}
			ri.Printf( PRINT_WARNING, "WARNING: unknown function '%s' in atiFragmentShader in shader '%s'\n", opTok, shader.name );
			return 0;
		}

		if ( ( writeColor && prevWriteColor ) || mergeAlpha ) {
			numOps++;
			if ( numOps >= 8 ) {
				ri.Printf( PRINT_WARNING, "WARNING: more than %i merged operations in atiFragmentShader in shader '%s'\n", 8, shader.name );
				return 0;
			}
		}
		if ( !MatchShaderToken( data_p, "(", "fragment instruction of atiFragmentShader" ) )
			return 0;
		if ( !ParseATIFS_FunctionArgs( data_p, fragInstructions[2 * numOps + writeAlpha].argument, argCount, outUsesInterpolator ) )
			return 0;
		if ( !prescale ) {
			scaleTok = Com_Parse( data_p );
			if ( !scaleTok[1] && ( *scaleTok == '*' || *scaleTok == '/' ) ) {
				isMultiply = *scaleTok == '*';
				numTok = Com_Parse( data_p );
				if ( numTok[1] || ( *numTok != '2' && *numTok != '4' && *numTok != '8' ) ) {
					ri.Printf( PRINT_WARNING, "WARNING: bad scale '%s' in atiFragmentShader in shader '%s'\n", numTok, shader.name );
					return 0;
				}
				if ( *numTok == '2' )
					scaleMod = isMultiply ? 1 : 8;
				else if ( *numTok == '4' )
					scaleMod = isMultiply ? 2 : 16;
				else
					scaleMod = isMultiply ? 4 : 32;
			} else {
				Com_UngetToken();
			}
		}
		if ( clampFlag ) {
			if ( !MatchShaderToken( data_p, ")", "clamped fragment instruction of atiFragmentShader" ) )
				return 0;
			scaleMod |= 0x40;
		}
		if ( !MatchShaderToken( data_p, ";", "fragment instruction of atiFragmentShader" ) )
			return 0;
		fragInstructions[2 * numOps + writeAlpha].operation = op;
		fragInstructions[2 * numOps + writeAlpha].destination = destReg;
		fragInstructions[2 * numOps + writeAlpha].destinationModifier = scaleMod;
		if ( writeColor ) {
			if ( writeAlpha )
				memcpy( &fragInstructions[2 * numOps], &fragInstructions[2 * numOps + 1], sizeof( *fragInstructions ) );
			fragInstructions[2 * numOps].colorMask = colorMask == GL_RGB ? 0 : colorMask;
		}
		prevWriteColor = writeColor;
		mergeAlpha = writeAlpha || op == GL_DOT4_ATI;
	}
}

typedef struct { ShaderATIRoutingInstruction textureRead[6]; ShaderATIFragmentInstruction instruction[16]; } ShaderATIFragmentPhase;
int ParseATIFS_Phase( char **data_p, ShaderATIFragmentPhase *phase, int phaseIndex, int *outUsesInterpolator ) {
	if ( !ParseATIFS_TexReads( data_p, phase->textureRead, phaseIndex ) )
		return 0;
	return ParseATIFS_FragOps( data_p, phase->instruction, phaseIndex, outUsesInterpolator ) != 0;
}

void ATIFS_ColorOp( const ShaderATIFragmentInstruction *inst ) {
	int op;

	op = inst->operation;
	switch ( op ) {
		case GL_MOV_ATI:
			qglColorFragmentOp1ATI( op, inst->destination, inst->colorMask, inst->destinationModifier, inst->argument[0].registerName, inst->argument[0].swizzle, inst->argument[0].modifier );
			break;
		case GL_ADD_ATI:
		case GL_MUL_ATI:
		case GL_SUB_ATI:
		case GL_DOT3_ATI:
		case GL_DOT4_ATI:
			qglColorFragmentOp2ATI(
				op,
				inst->destination,
				inst->colorMask,
				inst->destinationModifier,
				inst->argument[0].registerName,
				inst->argument[0].swizzle,
				inst->argument[0].modifier,
				inst->argument[1].registerName,
				inst->argument[1].swizzle,
				inst->argument[1].modifier );
			break;
		case GL_MAD_ATI:
		case GL_LERP_ATI:
		case GL_CND_ATI:
		case GL_CND0_ATI:
		case GL_DOT2_ADD_ATI:
			qglColorFragmentOp3ATI(
				op,
				inst->destination,
				inst->colorMask,
				inst->destinationModifier,
				inst->argument[0].registerName,
				inst->argument[0].swizzle,
				inst->argument[0].modifier,
				inst->argument[1].registerName,
				inst->argument[1].swizzle,
				inst->argument[1].modifier,
				inst->argument[2].registerName,
				inst->argument[2].swizzle,
				inst->argument[2].modifier );
			break;
		default:
			return;
	}
	return;
}

void ATIFS_AlphaOp( const ShaderATIFragmentInstruction *inst ) {
	int op;

	op = inst->operation;
	switch ( op ) {
		case GL_MOV_ATI:
			qglAlphaFragmentOp1ATI( op, inst->destination, inst->destinationModifier, inst->argument[0].registerName, inst->argument[0].swizzle, inst->argument[0].modifier );
			break;
		case GL_ADD_ATI:
		case GL_MUL_ATI:
		case GL_SUB_ATI:
		case GL_DOT3_ATI:
		case GL_DOT4_ATI:
			qglAlphaFragmentOp2ATI(
				op,
				inst->destination,
				inst->destinationModifier,
				inst->argument[0].registerName,
				inst->argument[0].swizzle,
				inst->argument[0].modifier,
				inst->argument[1].registerName,
				inst->argument[1].swizzle,
				inst->argument[1].modifier );
			break;
		case GL_MAD_ATI:
		case GL_LERP_ATI:
		case GL_CND_ATI:
		case GL_CND0_ATI:
		case GL_DOT2_ADD_ATI:
			qglAlphaFragmentOp3ATI(
				op,
				inst->destination,
				inst->destinationModifier,
				inst->argument[0].registerName,
				inst->argument[0].swizzle,
				inst->argument[0].modifier,
				inst->argument[1].registerName,
				inst->argument[1].swizzle,
				inst->argument[1].modifier,
				inst->argument[2].registerName,
				inst->argument[2].swizzle,
				inst->argument[2].modifier );
			break;
		default:
			return;
	}
	return;
}

typedef struct { ShaderATIConstantDefinition constants[8]; ShaderATIFragmentPhase phase[2]; } ShaderATIFragmentShaderState;
int ParseATIFragmentShader( char **data_p, shaderStage_t *stage, int stageActive ) {
	char *closingToken;
	int shaderId;
	int c;
	int j;
	int i;
	int err;
	int phaseIndex;
	int phaseCount;
	ShaderATIFragmentShaderState scratch;

	if ( !g_bStageRequires[14] ) {
		ri.Printf(
			PRINT_WARNING,
			"WARNING: shader '%s' uses atiFragmentShader without 'requires GL_ATI_fragment_shader'\n",
			shader.name );
		return 0;
	}
	if ( !MatchShaderToken( data_p, "{", "start of atiFragmentShader" ) )
		return 0;
	memset( &scratch, 0, sizeof( scratch ) );
	phaseCount = 0;
	if ( !ParseATIFS_ConstDefs( data_p, scratch.constants ) )
		return 0;
	if ( !ParseATIFS_TexReads( data_p, scratch.phase[0].textureRead, 0 ) )
		return 0;
	if ( !ParseATIFS_FragOps( data_p, scratch.phase[0].instruction, 0, &phaseCount ) )
		return 0;
	if ( phaseCount ) {
		closingToken = Com_Parse( data_p );
		if ( strcmp( closingToken, "}" ) ) {
			ri.Printf(
				PRINT_WARNING,
				"WARNING: missing '}' at end of atiFragmentShader... might be because 'col0' or 'col1' was referenced in first phase in shader %s\n",
				shader.name );
			return 0;
		}
		phaseCount = 1;
	} else {
		if ( !ParseATIFS_Phase( data_p, &scratch.phase[1], 1, &phaseCount ) )
			return 0;
		if ( !MatchShaderToken( data_p, "}", "end of atiFragmentShader" ) )
			return 0;
		phaseCount = 2;
	}
	if ( stageActive ) {
		shaderId = tr.fragmentShaderCount + 1;
		qglGetError();
		qglBindFragmentShaderATI( shaderId );
		qglBeginFragmentShaderATI();
		for ( c = 0; c < 8; c++ ) {
			if ( scratch.constants[c].defined )
				qglSetFragmentShaderConstantATI( c + GL_CON_0_ATI, scratch.constants[c].value );
		}
		for ( phaseIndex = 0; phaseIndex < phaseCount; phaseIndex++ ) {
			for ( j = 0; j < 6; j++ ) {
				if ( scratch.phase[phaseIndex].textureRead[j].source ) {
					if ( scratch.phase[phaseIndex].textureRead[j].sampleTexture )
						qglSampleMapATI( j + GL_REG_0_ATI, scratch.phase[phaseIndex].textureRead[j].source, scratch.phase[phaseIndex].textureRead[j].swizzle );
					else
						qglPassTexCoordATI( j + GL_REG_0_ATI, scratch.phase[phaseIndex].textureRead[j].source, scratch.phase[phaseIndex].textureRead[j].swizzle );
				}
			}
			for ( i = 0; i < 8; i++ ) {
				if ( !scratch.phase[phaseIndex].instruction[2 * i].operation && !scratch.phase[phaseIndex].instruction[2 * i + 1].operation )
					break;
				ATIFS_ColorOp( &scratch.phase[phaseIndex].instruction[2 * i] );
				ATIFS_AlphaOp( &scratch.phase[phaseIndex].instruction[2 * i + 1] );
			}
		}
		qglEndFragmentShaderATI();
		err = qglGetError();
		if ( err ) {
			qglBindFragmentShaderATI( 0 );
			qglDeleteFragmentShaderATI( shaderId );
			ri.Printf(
				PRINT_WARNING,
				"WARNING: glGetError() returned 0x%04X when compiling atiFragmentShader in shader %s\n",
				err,
				shader.name );
			return 0;
		}
		stage->atiFragmentShader = shaderId;
		qglBindFragmentShaderATI( 0 );
		++tr.fragmentShaderCount;
	}
	return 1;
}

int ParseVertexProgram( char **data_p, shaderStage_t *stage ) {
	char *token;
	vertexProgram_t *vertexProgram;

	token = Com_ParseOnLine( data_p );
	vertexProgram = R_FindVertexProgram( token );
	stage->vertexProgram = vertexProgram;
	if ( !vertexProgram ) {
		ri.Printf( PRINT_WARNING, "WARNING: couldn't load vertex program '%s' in shader '%s'\n", token, shader.name );
		return 0;
	}
	return 1;
}

int ParseStage(
		shaderStage_t *stage,
		char  **data_p,
		int     allowTextureName,
		int     imageTrack,
		int    *outStageActive ) {
	char   *token;
	int     bundleIndex;
	int     stageActive;
	int     multiplyImage;
	int     explicitDepthWrite;

	unsigned int depthMaskBits = GLS_DEPTHMASK_TRUE, srcBlendBits = 0, dstBlendBits = 0, alphaTestBits = 0, depthFuncBits = 0;
	unsigned int lightingBits;
	unsigned int textureShaderBits;
	unsigned int registerCombinerBits;
	unsigned int fragmentShaderBits;
	unsigned int vertexProgramBits;

	float imageColorScale[4];
	float constColor[3];

	int   i, j, k;
	int   parsedSrcBlend, parsedDstBlend;
	int   cubeImageFlags;
	image_t *image;
	int   oneShot;

	stage->flags |= SHADER_STAGE_ACTIVE;
	stage->bundle[0].texCoordComponentCount = 2;
	stage->bundle[0].textureEnvMode = GL_MODULATE;
	stageActive = 1;
	textureShaderBits = 0;
	registerCombinerBits = 0;
	fragmentShaderBits = 0;
	vertexProgramBits = 0;
	lightingBits = 0;
	bundleIndex = 0;
	explicitDepthWrite = 0;
	multiplyImage = 0;
	imageColorScale[0] = 1.0f;
	imageColorScale[1] = 1.0f;
	imageColorScale[2] = 1.0f;
	imageColorScale[3] = 1.0f;

	memset( g_bStageRequires, 0, 15 );

	for ( ;; ) {
		token = Com_Parse( data_p );

		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: no matching '}' found\n" );
			return 0;
		}

		if ( *token == '}' )
			break;

		if ( registerCombinerBits ) {
			ri.Printf( PRINT_WARNING, "WARNING: nvRegCombiners must be the last thing in a stage\n" );
			return 0;
		}

		if ( !Q_stricmp( token, "map" ) ) {
			image_t **outImage = &stage->bundle[bundleIndex].image[stage->bundle[bundleIndex].numImageAnimations];

			if ( !ParseImage( data_p, allowTextureName, stageActive, imageTrack,
			                  multiplyImage ? imageColorScale : 0, outImage ) )
				return 0;

			image = *outImage;
			if ( image ) {
				if ( ( shader.lightmapIndex >= 0 && image == tr.lightmaps[shader.lightmapIndex] )
					|| image == tr.identityLightImage
					|| image == tr.dlightImage ) {
					stage->bundle[bundleIndex].isLightmap = 1;
				}
				++stage->bundle[bundleIndex].numImageAnimations;
				if ( stage->bundle[bundleIndex].numImageAnimations > 1 && stage->bundle[bundleIndex].imageAnimationSpeed == 0.0f ) {
					ri.Printf( PRINT_WARNING,
						"WARNING: multiple 'map' specifications without preceding 'animmap' in shader'%s'\n",
						shader.name );
					return 0;
				}
			}
		} else if ( !Q_stricmp( token, "animMap" )
			|| !Q_stricmp( token, "oneshotanimMap" ) ) {
			oneShot = Q_stricmp( token, "oneshotanimMap" ) == 0;
			shader.needsFlags |= 0x10;
			token = Com_ParseOnLine( data_p );
			if ( !*token ) {
				ri.Printf( PRINT_WARNING,
					"WARNING: missing parameter for 'animMmap' keyword in shader '%s'\n",
					shader.name );
				return 0;
			}
			stage->bundle[bundleIndex].imageAnimationSpeed = (float)atof( token );
			stage->bundle[0].oneShotAnimMap = (byte)oneShot;
			Com_SkipRestOfLine( data_p );
		} else if ( !Q_stricmp( token, "videoMap" ) ) {
			int handle;
			shader.needsFlags |= 0x11;
			token = Com_ParseOnLine( data_p );
			if ( !*token ) {
				ri.Printf( PRINT_WARNING,
					"WARNING: missing parameter for 'videoMap' keyword in shader '%s'\n",
					shader.name );
				return 0;
			}
			if ( multiplyImage ) {
				ri.Printf( PRINT_WARNING,
					"WARNING: tried to use multiplyImage with videoMap in shader '%s'\n",
					shader.name );
				return 0;
			}
			handle = ri.CIN_PlayCinematic( token, 0, 0, 256, 256, 26 );
			stage->bundle[bundleIndex].videoMapHandle = handle;
			if ( handle != -1 ) {
				stage->bundle[bundleIndex].isVideoMap = 1;
				stage->bundle[bundleIndex].image[0] = tr.scratchImage[handle];
			}
		} else if ( !Q_stricmp( token, "cubeMap" ) ) {
			cubeImageFlags = 51;
			if ( ( shader.flags & SHADER_PICMIP2 ) != 0 )
				cubeImageFlags = 55;
			if ( ( shader.flags & SHADER_NOMIPMAPS ) != 0 )
				cubeImageFlags &= ~1;
			if ( ( shader.flags & SHADER_NOPICMIP ) != 0 )
				cubeImageFlags &= ~2;

			if ( !g_bStageRequires[6] ) {
				ri.Printf( PRINT_WARNING,
					"WARNING: shader '%s' uses cubeMap without 'requires GL_ARB_texture_cube_map'\n",
					shader.name );
				return 0;
			}

			token = Com_ParseOnLine( data_p );
			if ( !*token ) {
				ri.Printf( PRINT_WARNING,
					"WARNING: missing parameter for 'cubeMap' in shader '%s'\n",
					shader.name );
				return 0;
			}

			if ( !Q_stricmp( token, "$texturename" ) ) {
				if ( !allowTextureName ) {
					ri.Printf( PRINT_WARNING,
						"WARNING: $texturename used in shader '%s', which is not a shader type file\n",
						shader.name );
					return 0;
				}
				if ( !Q_stricmp( Com_ParseOnLine( data_p ), "+" ) )
					token = Com_ParseOnLine( data_p );
				else
					token = "";
				if ( stageActive ) {
					image = R_FindImageFile( token, GL_TEXTURE_CUBE_MAP_ARB, cubeImageFlags, 10,
					                         multiplyImage ? imageColorScale : 0, 1.0f );
					if ( !image ) {
						ri.Printf( PRINT_WARNING,
							"WARNING: R_FindImageFile could not find '%s' in shader '%s'\n",
							token, shader.name );
						return 0;
					}
					stage->bundle[bundleIndex].image[stage->bundle[bundleIndex].numImageAnimations] = image;
					if ( !stage->bundle[bundleIndex].numImageAnimations )
						stage->bundle[bundleIndex].texCoordComponentCount = 3;
					++stage->bundle[bundleIndex].numImageAnimations;
					if ( stage->bundle[bundleIndex].numImageAnimations > 1 && stage->bundle[bundleIndex].imageAnimationSpeed == 0.0f ) {
						ri.Printf( PRINT_WARNING,
							"WARNING: multiple 'cubemap' specifications without preceding 'animmap' in shader'%s'\n",
							shader.name );
						return 0;
					}
				}
			} else if ( stageActive ) {
				image = R_FindImageFile( token, GL_TEXTURE_CUBE_MAP_ARB, cubeImageFlags, imageTrack,
				                         multiplyImage ? imageColorScale : 0, 1.0f );
				if ( !image ) {
					ri.Printf( PRINT_WARNING,
						"WARNING: R_FindImageFile could not find '%s' in shader '%s'\n",
						token, shader.name );
					return 0;
				}
				stage->bundle[bundleIndex].image[stage->bundle[bundleIndex].numImageAnimations] = image;
				if ( !stage->bundle[bundleIndex].numImageAnimations )
					stage->bundle[bundleIndex].texCoordComponentCount = 3;
				++stage->bundle[bundleIndex].numImageAnimations;
				if ( stage->bundle[bundleIndex].numImageAnimations > 1 && stage->bundle[bundleIndex].imageAnimationSpeed == 0.0f ) {
					ri.Printf( PRINT_WARNING,
						"WARNING: multiple 'cubemap' specifications without preceding 'animmap' in shader'%s'\n",
						shader.name );
					return 0;
				}
			}
			Com_SkipRestOfLine( data_p );
		} else if ( !Q_stricmp( token, "waterMap" ) ) {
			if ( stage->bundle[bundleIndex].numImageAnimations ) {
				ri.Printf( PRINT_WARNING,
					"WARNING: multiple 'waterMap' must be only map in shader '%s'\n",
					shader.name );
				return 0;
			}
			if ( !ParseWaterMap( stage, data_p, bundleIndex ) )
				return 0;
			Com_SkipRestOfLine( data_p );
		} else if ( !Q_stricmp( token, "nvTexShader" ) ) {
			int ok;
			parseInfo->spaceDelimited = qfalse;
			ok = ParseNVTexShader( stage, data_p, bundleIndex );
			parseInfo->spaceDelimited = qtrue;
			if ( !ok )
				return 0;
			Com_SkipRestOfLine( data_p );
			textureShaderBits = GLS_TEXTURE_SHADER_NV;
		} else if ( !Q_stricmp( token, "nvRegCombiners" ) ) {
			int ok;
			parseInfo->spaceDelimited = qfalse;
			ok = ParseNVRegCombiners( stage, data_p );
			parseInfo->spaceDelimited = qtrue;
			if ( !ok )
				return 0;
			Com_SkipRestOfLine( data_p );
			registerCombinerBits = GLS_REGISTER_COMBINERS_NV;
		} else if ( !Q_stricmp( token, "atiFragmentShader" ) ) {
			int ok;
			parseInfo->spaceDelimited        = qfalse;
			parseInfo->negativeNumbers  = qfalse;
			ok = ParseATIFragmentShader( data_p, stage, stageActive );
			parseInfo->spaceDelimited        = qtrue;
			parseInfo->negativeNumbers  = qtrue;
			if ( !ok )
				return 0;
			Com_SkipRestOfLine( data_p );
			fragmentShaderBits = GLS_FRAGMENT_SHADER_ATI;
		} else if ( !Q_stricmp( token, "alphaFunc" ) ) {
			if ( bundleIndex ) {
				ri.Printf( PRINT_WARNING, "WARNING: 'alphaFunc' not allowed in nextbundle in shader '%s'\n",
				           shader.name );
				return 0;
			}
			token = Com_ParseOnLine( data_p );
			if ( !*token ) {
				ri.Printf( PRINT_WARNING,
					"WARNING: missing parameter for 'alphaFunc' keyword in shader '%s'\n",
					shader.name );
				return 0;
			}
			alphaTestBits = NameToAFunc( token );
		} else if ( !Q_stricmp( token, "depthfunc" ) ) {
			if ( bundleIndex ) {
				ri.Printf( PRINT_WARNING, "WARNING: 'depthFunc' not allowed in nextbundle in shader '%s'\n",
				           shader.name );
				return 0;
			}
			token = Com_ParseOnLine( data_p );
			if ( !*token ) {
				ri.Printf( PRINT_WARNING,
					"WARNING: missing parameter for 'depthfunc' keyword in shader '%s'\n",
					shader.name );
				return 0;
			}
			if ( !Q_stricmp( token, "lequal" ) )
				depthFuncBits = 0;
			else if ( !Q_stricmp( token, "equal" ) )
				depthFuncBits = GLS_DEPTHFUNC_EQUAL;
			else if ( !Q_stricmp( token, "always" ) )
				depthFuncBits = GLS_DEPTHFUNC_ALWAYS;
			else
				ri.Printf( PRINT_WARNING, "WARNING: unknown depthfunc '%s' in shader '%s'\n",
				           token, shader.name );
		} else if ( !Q_stricmp( token, "detail" ) ) {
			if ( bundleIndex ) {
				ri.Printf( PRINT_WARNING, "WARNING: 'detail' not allowed in nextbundle in shader '%s'\n",
				           shader.name );
				return 0;
			}
			stage->flags |= SHADER_STAGE_DETAIL;
		} else if ( !Q_stricmp( token, "perLight" ) ) {
			if ( bundleIndex ) {
				ri.Printf( PRINT_WARNING, "WARNING: 'perLight' not allowed in nextbundle in shader '%s'\n",
				           shader.name );
				return 0;
			}
			stage->flags |= SHADER_STAGE_PER_LIGHT;
		} else if ( !Q_stricmp( token, "fog" ) ) {
			if ( bundleIndex ) {
				ri.Printf( PRINT_WARNING, "WARNING: 'fog' not allowed in nextbundle in shader '%s'\n",
				           shader.name );
				return 0;
			}
			token = Com_ParseOnLine( data_p );
			if ( !*token ) {
				ri.Printf( PRINT_WARNING, "WARNING: missing parm for fog in shader '%s'\n", shader.name );
			} else if ( !Q_stricmp( token, "on" ) ) {
				stage->flags |= SHADER_STAGE_FOG;
			} else {
				stage->flags &= ~SHADER_STAGE_FOG;
			}
		} else if ( !Q_stricmp( token, "blendfunc" ) ) {
			token = Com_ParseOnLine( data_p );
			if ( !*token ) {
				ri.Printf( PRINT_WARNING, "WARNING: missing parm for blendFunc in shader '%s'\n",
				           shader.name );
				continue;
			}

			if ( !Q_stricmp( token, "add" ) ) {
				parsedSrcBlend = GLS_SRCBLEND_ONE;  parsedDstBlend = GLS_DSTBLEND_ONE;
			} else if ( !Q_stricmp( token, "filter" ) ) {
				parsedSrcBlend = GLS_SRCBLEND_DST_COLOR;  parsedDstBlend = GLS_DSTBLEND_ZERO;
			} else if ( !Q_stricmp( token, "blend" ) ) {
				parsedSrcBlend = GLS_SRCBLEND_SRC_ALPHA;  parsedDstBlend = GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA;
			} else {
				parsedSrcBlend = NameToSrcBlendMode( token );
				token = Com_ParseOnLine( data_p );
				if ( !*token ) {
					ri.Printf( PRINT_WARNING, "WARNING: missing parm for localFunc in shader '%s'\n",
					           shader.name );
					continue;
				}
				parsedDstBlend = NameToDstBlendMode( token );
			}

			if ( bundleIndex ) {
				if ( parsedSrcBlend == GLS_SRCBLEND_ONE && parsedDstBlend == GLS_DSTBLEND_ONE ) {
					if ( !g_bStageRequires[7] ) {
						ri.Printf( PRINT_WARNING,
							"WARNING: shader '%s' uses optional GL_ARB_texture_env_add without suitable 'requires' statement\n",
							shader.name );
						return 0;
					}
					stage->bundle[bundleIndex].textureEnvMode = GL_ADD;
				} else if ( ( parsedSrcBlend == GLS_SRCBLEND_DST_COLOR && parsedDstBlend == GLS_DSTBLEND_ZERO )
				       || ( parsedSrcBlend == GLS_SRCBLEND_ZERO && parsedDstBlend == GLS_DSTBLEND_SRC_COLOR ) ) {
					stage->bundle[bundleIndex].textureEnvMode = GL_MODULATE;
				} else if ( parsedSrcBlend == GLS_SRCBLEND_SRC_ALPHA && parsedDstBlend == GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA ) {
					stage->bundle[bundleIndex].textureEnvMode = GL_DECAL;
				} else {
					ri.Printf( PRINT_WARNING, "WARNING: bad blendFunc for nextbundle %i in shader '%s'\n",
					           bundleIndex, shader.name );
					return 0;
				}
			} else {
				srcBlendBits = parsedSrcBlend;
				dstBlendBits = parsedDstBlend;
			}

			if ( !explicitDepthWrite )
				depthMaskBits = 0;
		} else if ( !Q_stricmp( token, "rgbGen" ) ) {
			int constantLighting;

			if ( bundleIndex ) {
				ri.Printf( PRINT_WARNING, "WARNING: 'rgbGen' not allowed in nextbundle in shader '%s'\n",
				           shader.name );
				return 0;
			}
			token = Com_ParseOnLine( data_p );
			if ( !*token ) {
				ri.Printf( PRINT_WARNING, "WARNING: missing parameters for rgbGen in shader '%s'\n",
				           shader.name );
				continue;
			}

			lightingBits = 0;
			if ( !Q_stricmp( token, "wave" ) ) {
				shader.needsFlags |= 1;
				ParseWaveForm( data_p, &stage->rgbWave );
				stage->rgbGen = CGEN_WAVEFORM;
				continue;
			}

			if ( !Q_stricmp( token, "const" ) || !Q_stricmp( token, "constLighting" ) ) {
				constantLighting = !Q_stricmp( token, "constLighting" );
				ParseVector( data_p, 3, (float *)constColor );
				if ( constantLighting ) {
					constColor[0] = tr.identityLight * constColor[0];
					constColor[1] = tr.identityLight * constColor[1];
					constColor[2] = tr.identityLight * constColor[2];
				}
				stage->constantColor[0] = (char)(int)( constColor[0] * 255.0f );
				stage->constantColor[1] = (char)(int)( constColor[1] * 255.0f );
				stage->constantColor[2] = (char)(int)( constColor[2] * 255.0f );
				stage->rgbGen = CGEN_CONST;
				continue;
			}
			if ( !Q_stricmp( token, "identity" ) ) {
				stage->rgbGen = CGEN_IDENTITY;
				continue;
			}
			if ( !Q_stricmp( token, "identityLighting" ) ) {
				stage->rgbGen = CGEN_IDENTITY_LIGHTING;
				continue;
			}
			if ( !Q_stricmp( token, "entity" ) ) {
				stage->rgbGen = CGEN_ENTITY;
				continue;
			}
			if ( !Q_stricmp( token, "oneMinusEntity" ) ) {
				stage->rgbGen = CGEN_ONE_MINUS_ENTITY;
				continue;
			}
			if ( !Q_stricmp( token, "vertex" ) ) {
				shader.needsFlags |= 0x40;
				stage->rgbGen = CGEN_VERTEX;
				if ( !stage->alphaGen )
					stage->alphaGen = AGEN_VERTEX;
				continue;
			}
			if ( !Q_stricmp( token, "exactVertex" ) ) {
				shader.needsFlags |= 0x40;
				stage->rgbGen = CGEN_EXACT_VERTEX;
				if ( !stage->alphaGen )
					stage->alphaGen = AGEN_VERTEX;
				continue;
			}
			if ( !Q_stricmp( token, "lightingAmbient" ) ) {
				stage->rgbGen   = CGEN_LIGHTING_AMBIENT;
				lightingBits = GLS_LIGHTING;
				continue;
			}
			if ( !Q_stricmp( token, "lightingDiffuse" ) ) {
				stage->rgbGen   = CGEN_LIGHTING_DIFFUSE;
				lightingBits = GLS_LIGHTING;
				continue;
			}
			if ( !Q_stricmp( token, "oneMinusVertex" ) ) {
				shader.needsFlags |= 0x40;
				stage->rgbGen = CGEN_ONE_MINUS_VERTEX;
				continue;
			}
			if ( !Q_stricmp( token, "lightingPrecalc" ) ) {
				stage->rgbGen = CGEN_LIGHTING_PRECALC;
				continue;
			}
			{
				ri.Printf( PRINT_WARNING, "WARNING: unknown rgbGen parameter '%s' in shader '%s'\n",
				           token, shader.name );
				Com_SkipRestOfLine( data_p );
			}
		} else if ( !Q_stricmp( token, "alphaGen" ) ) {
			if ( bundleIndex ) {
				ri.Printf( PRINT_WARNING, "WARNING: 'alphaGen' not allowed in nextbundle in shader '%s'\n",
				           shader.name );
				return 0;
			}
			token = Com_ParseOnLine( data_p );
			if ( !*token ) {
				ri.Printf( PRINT_WARNING, "WARNING: missing parameters for alphaGen in shader '%s'\n",
				           shader.name );
				continue;
			}

			if ( !Q_stricmp( token, "wave" ) ) {
				shader.needsFlags |= 1;
				ParseWaveForm( data_p, &stage->alphaWave );
				stage->alphaGen = AGEN_WAVEFORM;
				continue;
			}
			if ( !Q_stricmp( token, "const" ) ) {
				stage->constantColor[3] =
						(char)(int)( atof( Com_ParseOnLine( data_p ) ) * 255.0 );
				stage->alphaGen = AGEN_CONST;
				continue;
			}
			if ( !Q_stricmp( token, "constLighting" ) ) {
				stage->constantColor[3] =
						(char)(int)( atof( Com_ParseOnLine( data_p ) ) * tr.identityLight * 255.0 );
				stage->alphaGen = AGEN_CONST;
				continue;
			}
			if ( !Q_stricmp( token, "identity" ) ) {
				stage->alphaGen = AGEN_IDENTITY;
				continue;
			}
			if ( !Q_stricmp( token, "entity" ) ) {
				stage->alphaGen = AGEN_ENTITY;
				continue;
			}
			if ( !Q_stricmp( token, "oneMinusEntity" ) ) {
				stage->alphaGen = AGEN_ONE_MINUS_ENTITY;
				continue;
			}
			if ( !Q_stricmp( token, "vertex" ) ) {
				shader.needsFlags |= 0x40;
				stage->alphaGen = AGEN_VERTEX;
				continue;
			}
			if ( !Q_stricmp( token, "lightingSpecular" ) ) {
				stage->alphaGen = AGEN_LIGHTING_SPECULAR;
				continue;
			}
			if ( !Q_stricmp( token, "oneMinusVertex" ) ) {
				shader.needsFlags |= 0x40;
				stage->alphaGen = AGEN_ONE_MINUS_VERTEX;
				continue;
			}
			if ( !Q_stricmp( token, "portal" ) ) {
				stage->alphaGen = AGEN_PORTAL;
				token = Com_ParseOnLine( data_p );
				if ( token[0] == 0 ) {
					shader.portalRange = 256.0f;
					ri.Printf( PRINT_WARNING,
						"WARNING: missing range parameter for alphaGen portal in shader '%s', defaulting to 256\n",
						shader.name );
				} else {
					shader.portalRange = (float)atof( token );
				}
				continue;
			}
			if ( !Q_stricmp( token, "dot" ) ) {
				shader.needsFlags |= 2;
				stage->alphaGen = AGEN_DOT;
				continue;
			}
			if ( !Q_stricmp( token, "oneMinusDot" ) ) {
				shader.needsFlags |= 2;
				stage->alphaGen = AGEN_ONE_MINUS_DOT;
				continue;
			}
			if ( !Q_stricmp( token, "onePlusDot" ) ) {
				shader.needsFlags |= 2;
				stage->alphaGen = AGEN_ONE_PLUS_DOT;
				continue;
			}
			if ( !Q_stricmp( token, "negativeDot" ) ) {
				shader.needsFlags |= 2;
				stage->alphaGen = AGEN_NEGATIVE_DOT;
				continue;
			}
			{
				ri.Printf( PRINT_WARNING, "WARNING: unknown alphaGen parameter '%s' in shader '%s'\n",
				           token, shader.name );
			}
		} else if ( !Q_stricmp( token, "texgen" ) || !Q_stricmp( token, "tcGen" ) ) {
			if ( !stageActive ) {
				Com_SkipRestOfLine( data_p );
				continue;
			}
			if ( !stage->bundle[bundleIndex].image[0] ) {
				ri.Printf( PRINT_WARNING, "WARNING: texgen before image in shader '%s'\n", shader.name );
				return 0;
			}
			token = Com_ParseOnLine( data_p );
			if ( !*token ) {
				ri.Printf( PRINT_WARNING, "WARNING: missing texgen parm in shader '%s'\n", shader.name );
				continue;
			}

			if ( !Q_stricmp( token, "normal" ) ) {
				shader.needsFlags |= 2;   stage->bundle[bundleIndex].tcGen = TCGEN_NORMAL;  stage->bundle[bundleIndex].texCoordComponentCount = 3;
			} else if ( !Q_stricmp( token, "tangent" ) ) {
				shader.needsFlags |= 4;   stage->bundle[bundleIndex].tcGen = TCGEN_TANGENT;  stage->bundle[bundleIndex].texCoordComponentCount = 3;
			} else if ( !Q_stricmp( token, "binormal" ) ) {
				shader.needsFlags |= 8;   stage->bundle[bundleIndex].tcGen = TCGEN_BINORMAL;  stage->bundle[bundleIndex].texCoordComponentCount = 3;
			} else if ( !Q_stricmp( token, "tbn_x" ) ) {
				shader.needsFlags |= 0xE; stage->bundle[bundleIndex].tcGen = TCGEN_TBN_X; stage->bundle[bundleIndex].texCoordComponentCount = 3;
			} else if ( !Q_stricmp( token, "tbn_y" ) ) {
				shader.needsFlags |= 0xE; stage->bundle[bundleIndex].tcGen = TCGEN_TBN_Y; stage->bundle[bundleIndex].texCoordComponentCount = 3;
			} else if ( !Q_stricmp( token, "tbn_z" ) ) {
				shader.needsFlags |= 0xE; stage->bundle[bundleIndex].tcGen = TCGEN_TBN_Z; stage->bundle[bundleIndex].texCoordComponentCount = 3;
			} else if ( !Q_stricmp( token, "eyeToVertex" ) ) {
				stage->bundle[bundleIndex].tcGen = TCGEN_EYE_TO_VERTEX; stage->bundle[bundleIndex].texCoordComponentCount = 3;
			} else if ( !Q_stricmp( token, "vertexToEye" ) ) {
				stage->bundle[bundleIndex].tcGen = TCGEN_VERTEX_TO_EYE; stage->bundle[bundleIndex].texCoordComponentCount = 3;
			} else if ( !Q_stricmp( token, "reflection" ) ) {
				shader.needsFlags |= 2;   stage->bundle[bundleIndex].tcGen = TCGEN_REFLECTION; stage->bundle[bundleIndex].texCoordComponentCount = 3;
			} else if ( !Q_stricmp( token, "lightvector" ) ) {
				stage->bundle[bundleIndex].tcGen = TCGEN_LIGHT_VECTOR; stage->bundle[bundleIndex].texCoordComponentCount = 3;
			} else if ( !Q_stricmp( token, "lighthalfangle" ) ) {
				stage->bundle[bundleIndex].tcGen = TCGEN_LIGHT_HALF_ANGLE; stage->bundle[bundleIndex].texCoordComponentCount = 3;
			} else if ( !Q_stricmp( token, "sunhalfangle" ) ) {
				stage->bundle[bundleIndex].tcGen = TCGEN_SUN_HALF_ANGLE; stage->bundle[bundleIndex].texCoordComponentCount = 3;
			} else if ( !Q_stricmp( token, "nv_dot_product_reflect_cube_map_eye_from_qs_1of3" ) ) {
				shader.needsFlags |= 0xE; stage->bundle[bundleIndex].tcGen = TCGEN_NV_DOT_REFLECT_CUBE_1; stage->bundle[bundleIndex].texCoordComponentCount = 4;
			} else if ( !Q_stricmp( token, "nv_dot_product_reflect_cube_map_eye_from_qs_2of3" ) ) {
				shader.needsFlags |= 0xE; stage->bundle[bundleIndex].tcGen = TCGEN_NV_DOT_REFLECT_CUBE_2; stage->bundle[bundleIndex].texCoordComponentCount = 4;
			} else if ( !Q_stricmp( token, "nv_dot_product_reflect_cube_map_eye_from_qs_3of3" ) ) {
				shader.needsFlags |= 0xE; stage->bundle[bundleIndex].tcGen = TCGEN_NV_DOT_REFLECT_CUBE_3; stage->bundle[bundleIndex].texCoordComponentCount = 4;
			} else if ( !Q_stricmp( token, "environment" ) ) {
				shader.needsFlags |= 2;   stage->bundle[bundleIndex].tcGen = TCGEN_ENVIRONMENT_MAPPED;
			} else if ( !Q_stricmp( token, "lightmap" ) ) {
				shader.needsFlags |= 0x20; stage->bundle[bundleIndex].tcGen = TCGEN_LIGHTMAP;
			} else if ( !Q_stricmp( token, "texture" ) || !Q_stricmp( token, "base" ) ) {
				shader.needsFlags |= 0x10; stage->bundle[bundleIndex].tcGen = TCGEN_TEXTURE;
			} else if ( !Q_stricmp( token, "vector" ) ) {
				ParseVector( data_p, 3, stage->bundle[bundleIndex].tcGenVectors[0] );
				ParseVector( data_p, 3, stage->bundle[bundleIndex].tcGenVectors[1] );
				stage->bundle[bundleIndex].tcGen = TCGEN_VECTOR;
			} else {
				ri.Printf( PRINT_WARNING, "WARNING: unknown or invalid texgen parm '%s' in shader '%s'\n",
				           token, shader.name );
			}
		} else if ( !Q_stricmp( token, "tcMod" ) ) {
			char tcModText[1024] = "";
			for ( ;; ) {
				token = Com_ParseOnLine( data_p );
				if ( !*token )
					break;
				strcat( tcModText, token );
				strcat( tcModText, " " );
			}
			if ( stageActive ) {
				ParseTexMod( bundleIndex, stage, tcModText );
			}
		} else if ( !Q_stricmp( token, "depthwrite" ) ) {
			if ( bundleIndex ) {
				ri.Printf( PRINT_WARNING, "WARNING: 'depthwrite' not allowed in nextbundle in shader '%s'\n",
				           shader.name );
				return 0;
			}
			depthMaskBits      = GLS_DEPTHMASK_TRUE;
			explicitDepthWrite = 1;
		} else if ( !Q_stricmp( token, "nextbundle" ) ) {
			if ( stageActive && !stage->bundle[bundleIndex].image[0] ) {
				ri.Printf( PRINT_WARNING, "WARNING: shader '%s' has bundle with no map\n", shader.name );
				return 0;
			}

			++bundleIndex;
			if ( bundleIndex >= 2 ) {
				for ( k = bundleIndex; ; ++k ) {
					if ( k >= 8 ) {
						ri.Printf( PRINT_WARNING,
							"WARNING: shader '%s' has %i or more bundles without suitable 'requires GL_MAX_TEXTURE_UNITS_ARB\n",
							shader.name, bundleIndex + 1 );
						return 0;
					}
					if ( g_bStageRequires[k - 2] )
						break;
				}
			}
			stage->bundle[bundleIndex].texCoordComponentCount = 2;
			stage->bundle[bundleIndex].textureEnvMode = GL_MODULATE;
			imageColorScale[0] = 1.0f;
			imageColorScale[1] = 1.0f;
			imageColorScale[2] = 1.0f;
			imageColorScale[3] = 1.0f;
			multiplyImage = 0;
		} else if ( !Q_stricmp( token, "requires" ) ) {
			if ( bundleIndex ) {
				ri.Printf( PRINT_WARNING, "WARNING: 'requires' not allowed in nextbundle in shader '%s'\n",
				           shader.name );
				return 0;
			}
			if ( stage->bundle[0].image[0] ) {
				ri.Printf( PRINT_WARNING,
					"WARNING: 'requires' should be before textures are specified in shader '%s'\n",
					shader.name );
				return 0;
			}
			stageActive &= ParseStageRequirements( data_p, 0 );
		} else if ( !Q_stricmp( token, "texEnvCombine" ) ) {
			int ok;
			if ( !g_bStageRequires[8] ) {
				ri.Printf( PRINT_WARNING,
					"WARNING: shader '%s' uses texEnvCombine without 'requires GL_ARB_texture_env_combine'\n",
					shader.name );
				return 0;
			}
			parseInfo->spaceDelimited = qfalse;
			ok = ParseTextureEnvCombine( &stage->bundle[bundleIndex], data_p );
			parseInfo->spaceDelimited = qtrue;
			if ( !ok )
				return 0;
		} else if ( !Q_stricmp( token, "vertexProgram" ) ) {
			if ( bundleIndex ) {
				ri.Printf( PRINT_WARNING, "WARNING: 'vertexProgram' not allowed in nextbundle in shader '%s'\n",
				           shader.name );
				return 0;
			}
			if ( !g_bStageRequires[10] ) {
				ri.Printf( PRINT_WARNING,
					"WARNING: shader '%s' uses vertexProgram without 'requires GL_ARB_vertex_program'\n",
					shader.name );
				return 0;
			}
			vertexProgramBits = GLS_VERTEX_PROGRAM_ARB;
			if ( !ParseVertexProgram( data_p, stage ) )
				return 0;
			shader.needsFlags |= 0x102;
			stage->flags |= SHADER_STAGE_NORMAL_ARRAY;
		} else if ( !Q_stricmp( token, "multiplyImage" ) ) {
			if ( stage->bundle[bundleIndex].image[0] ) {
				ri.Printf( PRINT_WARNING,
					"WARNING: shader '%s' uses 'multiplyImage' after the images are defined\n",
					shader.name );
				return 0;
			}

			for ( j = 0; j < 4; ++j ) {
				token = Com_ParseOnLine( data_p );
				if ( !*token )
					break;
				if ( !_stricmp( token, "identityLighting" ) ) {
					imageColorScale[j] = tr.identityLight;
				} else {
					char c = *token;
					if ( ( c < '0' || c > '9' ) && c != '.' && c != '+' ) {
						ri.Printf( PRINT_WARNING,
							"WARNING: argument '%s' to multiplyImage in shader '%s' should be 'identityLighting' or a number >= 0\n",
							token, shader.name );
						return 0;
					}
					imageColorScale[j] = (float)atof( token );
				}
			}

			if ( !j ) {
				ri.Printf( PRINT_WARNING, "WARNING: missing arguments to 'multiplyImage' in shader '%s'\n",
				           shader.name );
				return 0;
			}
			if ( j == 2 )
				imageColorScale[3] = imageColorScale[2];
			else if ( j != 4 )
				imageColorScale[3] = 1.0f;
			if ( j < 3 ) {
				imageColorScale[1] = imageColorScale[0];
				imageColorScale[2] = imageColorScale[0];
			}
			multiplyImage = 1;
		} else {
			ri.Printf( PRINT_WARNING, "WARNING: unknown parameter '%s' in shader '%s'\n",
			           token, shader.name );
			return 0;
		}
	}

	if ( stageActive && !stage->bundle[bundleIndex].image[0] ) {
		ri.Printf( PRINT_WARNING, "WARNING: shader '%s' has bundle with no map\n", shader.name );
		return 0;
	}

	if ( textureShaderBits ) {
		for ( i = 0; i < glConfig.maxActiveTextures; ++i ) {
			if ( !stage->bundle[i].nvTextureShader ) {
				stage->bundle[i].nvTextureShader = (nvTextureShader_t *)ri.Hunk_Alloc( sizeof( nvTextureShader_t ) );
				if ( !stage->bundle[i].image[0] )
					stage->bundle[i].nvTextureShader->operation = 0;
				else
					stage->bundle[i].nvTextureShader->operation = stage->bundle[i].image[0]->target;
			}
		}
	}

	if ( !stage->rgbGen ) {
		if ( !srcBlendBits || srcBlendBits == GLS_SRCBLEND_ONE || srcBlendBits == GLS_SRCBLEND_SRC_ALPHA )
			stage->rgbGen = CGEN_IDENTITY_LIGHTING;
		else
			stage->rgbGen = CGEN_IDENTITY;
	}

	if ( srcBlendBits == GLS_SRCBLEND_ONE && dstBlendBits == GLS_DSTBLEND_ZERO ) {
		srcBlendBits  = 0;
		dstBlendBits  = 0;
		depthMaskBits = GLS_DEPTHMASK_TRUE;
	}

	if ( !stage->alphaGen ) {
		int rgbGen = stage->rgbGen;
		if ( rgbGen == CGEN_IDENTITY || rgbGen == CGEN_LIGHTING_AMBIENT || rgbGen == CGEN_LIGHTING_DIFFUSE )
			stage->alphaGen = AGEN_SKIP;
	}

	stage->stateBits = depthMaskBits | srcBlendBits | dstBlendBits | alphaTestBits
	           | depthFuncBits | textureShaderBits | registerCombinerBits
	           | fragmentShaderBits | vertexProgramBits | lightingBits;
	*outStageActive = stageActive;
	return 1;
}


/*
=================
ParseDeform
=================
*/
void ParseDeform( char **text ) {
	deformStage_t *ds;
	char  *token;
	int    prevNumDeforms;
	int textNum;
	float scale;
	float mag;
	int    count;

	token = Com_ParseOnLine( text );

	if ( !token[0] ) {
		ri.Printf( PRINT_WARNING, "WARNING: missing deform parm in shader '%s'\n", shader.name );
		return;
	}

	prevNumDeforms = shader.numDeforms;
	if ( shader.numDeforms == MAX_SHADER_DEFORMS ) {
		ri.Printf( PRINT_WARNING, "WARNING: MAX_SHADER_DEFORMS in '%s'\n", shader.name );
		return;
	}

	ds = &shader.deforms[shader.numDeforms];

	if ( !Q_stricmp( token, "projectionShadow" ) ) {
		ds->deformation = 8;
		++shader.numDeforms;
		return;
	}
	if ( !Q_stricmp( token, "autosprite" ) ) {
		ds->deformation = 9;
		++shader.numDeforms;
		return;
	}
	if ( !Q_stricmp( token, "autosprite2" ) ) {
		ds->deformation = 10;
		++shader.numDeforms;
		return;
	}
	if ( !Q_stricmpn( token, "text", 4 ) ) {
		textNum = token[4] - 48;
		if ( textNum < 0 || textNum > 7 )
			textNum = 0;
		ds->deformation = textNum + 11;
		++shader.numDeforms;
		return;
	}
	if ( !Q_stricmp( token, "bulge" ) ) {
		shader.needsFlags |= 0x13;
		token = Com_ParseOnLine( text );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing deformVertexes bulge parm in shader '%s'\n", shader.name );
			return;
		}
		ds->bulgeWidth = atof( token );
		token = Com_ParseOnLine( text );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing deformVertexes bulge parm in shader '%s'\n", shader.name );
			return;
		}
		ds->bulgeHeight = atof( token );
		token = Com_ParseOnLine( text );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing deformVertexes bulge parm in shader '%s'\n", shader.name );
			return;
		}
		ds->bulgeSpeed = atof( token );
		shader.boundsExpansion = fabs( ds->bulgeHeight ) + shader.boundsExpansion;
		ds->deformation = 6;
		++shader.numDeforms;
		return;
	}

	if ( !Q_stricmp( token, "wave" ) ) {
		shader.needsFlags |= 3;
		token = Com_ParseOnLine( text );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing deformVertexes parm in shader '%s'\n", shader.name );
			return;
		}
		if ( atof( token ) != 0 ) {
			ds->deformationSpread = 1.0f / (float)atof( token );
		} else {
			ds->deformationSpread = 100.0f;
			ri.Printf( PRINT_WARNING, "WARNING: illegal div value of 0 in deformVertexes command for shader '%s'\n", shader.name );
		}
		ParseWaveForm( text, &ds->deformationWave );
		shader.boundsExpansion = MaxWaveFormDeformation( &ds->deformationWave ) + shader.boundsExpansion;
		ds->deformation = 1;
		++shader.numDeforms;
	} else if ( !Q_stricmp( token, "flap" ) ) {
		shader.needsFlags |= 0x13;
		token = Com_ParseOnLine( text );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: missing flap axis in shader '%s'\n", shader.name );
			return;
		}
		if ( !Q_stricmp( token, "s" ) || !Q_stricmp( token, "x" ) ) {
			ds->deformation = 2;
		} else if ( !Q_stricmp( token, "t" ) || !Q_stricmp( token, "y" ) ) {
			ds->deformation = 3;
		} else {
			ri.Printf( PRINT_WARNING, "WARNING: flap axis must be one of (s, t, x, y) in shader '%s'\n", shader.name );
			return;
		}
		token = Com_ParseOnLine( text );
		if ( atof( token ) != 0 ) {
			ds->deformationSpread = 1.0f / (float)atof( token );
		} else {
			ds->deformationSpread = 100.0f;
			ri.Printf( PRINT_WARNING, "WARNING: illegal div value of 0 in deformVertexes command for shader '%s'\n", shader.name );
		}
		ParseWaveForm( text, &ds->deformationWave );
		shader.boundsExpansion = MaxWaveFormDeformation( &ds->deformationWave ) + shader.boundsExpansion;
		++shader.numDeforms;
	} else if ( !Q_stricmp( token, "normal" ) ) {
		shader.needsFlags |= 3;
		token = Com_ParseOnLine( text );
		if ( *token ) {
			ds->deformationWave.amplitude = atof( token );
			token = Com_ParseOnLine( text );
			if ( *token ) {
				ds->deformationWave.frequency = atof( token );
				ds->deformation = 4;
				++shader.numDeforms;
				return;
			}
		}
		ri.Printf( PRINT_WARNING, "WARNING: missing deformVertexes parm in shader '%s'\n", shader.name );
	} else if ( !Q_stricmp( token, "syncnormal" ) ) {
		shader.needsFlags |= 3;
		if ( !prevNumDeforms || ( ds - 1 )->deformation != 1 ) {
			ri.Printf(
				PRINT_WARNING,
				"WARNING: deformVertexes syncNormal must follow deformVertexes wave in shader '%s'\n",
				shader.name );
		} else {
			memcpy( ds, ds - 1, sizeof( *ds ) );
			token = Com_ParseOnLine( text );
			if ( !*token ) {
				ri.Printf( PRINT_WARNING, "WARNING: missing scale to syncNormal in shader '%s'\n", shader.name );
				return;
			}
			scale = atof( token ) * ds->deformationWave.amplitude;
			ds->deformation = 5;
			ds->deformationWave.amplitude = scale;
			++shader.numDeforms;
		}
	} else if ( !Q_stricmp( token, "move" ) ) {
		shader.needsFlags |= 1;
		for ( count = 0; count < 3; count++ ) {
			token = Com_ParseOnLine( text );
			if ( !*token ) {
				ri.Printf( PRINT_WARNING, "WARNING: missing deformVertexes parm in shader '%s'\n", shader.name );
				return;
			}
			ds->moveVector[count] = atof( token );
		}
		ParseWaveForm( text, &ds->deformationWave );
		mag = sqrt( ds->moveVector[0] * ds->moveVector[0] + ds->moveVector[1] * ds->moveVector[1] + ds->moveVector[2] * ds->moveVector[2] );
		shader.boundsExpansion = MaxWaveFormDeformation( &ds->deformationWave ) * mag + shader.boundsExpansion;
		ds->deformation = 7;
		++shader.numDeforms;
	} else {
		ri.Printf( PRINT_WARNING, "WARNING: unknown deformVertexes subtype '%s' found in shader '%s'\n", token, shader.name );
	}
}

void ParseSkyParms( char **data_p, int imageTrack ) {
	char  *token;
	int    i, j;
	image_t *image;
	float cloudHeight;
	char   filename[MAX_QPATH];

	if ( parseInfo->ungetReady ) {
		parseInfo->ungetReady = qfalse;
		if ( parseInfo->spaceDelimited == qfalse ) {
			token = parseInfo->token;
			goto sky_first_token;
		}
		*data_p = parseInfo->backup_text;
		parseInfo->lines = parseInfo->backup_lines;
	}
	token = Com_ParseExt( data_p, qfalse );
sky_first_token:

	if ( !*token ) {
		ri.Printf( PRINT_WARNING, "WARNING: 'skyParms' missing parameter in shader '%s'\n", shader.name );
		return;
	}

	if ( strcmp( token, "-" ) ) {
		for ( i = 0; i < 6; ++i ) {
			Com_sprintf( filename, 64, "%s_%s.tga", token, skySuffix[i] );
			image = R_FindImageFile( filename, GL_TEXTURE_2D, IMAGE_FLAG_MIPMAP | IMAGE_FLAG_ALLOW_PICMIP | IMAGE_FLAG_CLAMP_S | IMAGE_FLAG_CLAMP_T, imageTrack, 0, 1.0f );
			shader.sky.outerbox[i] = image;
			if ( !image )
				shader.sky.outerbox[i] = tr.defaultImage;
		}
	}

	if ( parseInfo->ungetReady ) {
		parseInfo->ungetReady = qfalse;
		if ( parseInfo->spaceDelimited == qfalse )
			token = parseInfo->token;
		else {
			*data_p = parseInfo->backup_text;
			parseInfo->lines = parseInfo->backup_lines;
			token = Com_ParseExt( data_p, qfalse );
		}
	} else
		token = Com_ParseExt( data_p, qfalse );

	if ( !token[0] ) {
		ri.Printf( PRINT_WARNING, "WARNING: 'skyParms' missing parameter in shader '%s'\n", shader.name );
		return;
	}

	cloudHeight = atof( token );
	shader.sky.cloudHeight = cloudHeight;
	if ( cloudHeight == 0.0f )
		shader.sky.cloudHeight = 512.0f;
	R_InitSkyTexCoords( shader.sky.cloudHeight );

	if ( parseInfo->ungetReady ) {
		parseInfo->ungetReady = qfalse;
		if ( parseInfo->spaceDelimited == qfalse )
			token = parseInfo->token;
		else {
			*data_p = parseInfo->backup_text;
			parseInfo->lines = parseInfo->backup_lines;
			token = Com_ParseExt( data_p, qfalse );
		}
	} else
		token = Com_ParseExt( data_p, qfalse );

	if ( !token[0] ) {
		ri.Printf( PRINT_WARNING, "WARNING: 'skyParms' missing parameter in shader '%s'\n", shader.name );
		return;
	}

	if ( strcmp( token, "-" ) ) {
		for ( j = 0; j < 6; ++j ) {
			Com_sprintf( filename, 64, "%s_%s.tga", token, skySuffix[j] );
			image = R_FindImageFile( filename, GL_TEXTURE_2D, IMAGE_FLAG_MIPMAP | IMAGE_FLAG_ALLOW_PICMIP | IMAGE_FLAG_CLAMP_S | IMAGE_FLAG_CLAMP_T, imageTrack, 0, 1.0f );
			shader.sky.innerbox[j] = image;
			if ( !image )
				shader.sky.innerbox[j] = tr.defaultImage;
		}
	}

	shader.flags |= SHADER_SKY;
}

int ParseSort( char **data_p ) {
	char  *token;
	double sortValue;

	token = Com_ParseOnLine( data_p );
	if ( !token[0] ) {
		ri.Printf( PRINT_WARNING, "WARNING: missing sort parameter in shader '%s'\n",
		           shader.name );
		return 0;
	}

	if ( !Q_stricmp( token, "portal" ) ) { shader.sort = 1.0f; return 1; }
	if ( !Q_stricmp( token, "sky" ) ) { shader.sort = 2.0f; return 1; }
	if ( !Q_stricmp( token, "ocean" ) ) { shader.sort = 3.0f; return 1; }
	if ( !Q_stricmp( token, "boathull" ) ) { shader.sort = 4.0f; return 1; }
	if ( !Q_stricmp ( token, "opaque"          ) )   { shader.sort = 5.0f; return 1; }
	if ( !Q_stricmp ( token, "decal"           ) )   { shader.sort = 6.0f; return 1; }
	if ( !Q_stricmp ( token, "seeThrough"      ) )   { shader.sort = 7.0f; return 1; }
	if ( !Q_stricmp ( token, "banner"          ) )   { shader.sort = 8.0f; return 1; }
	if ( !Q_stricmp ( token, "underwater"      ) )   { shader.sort = 10.0f; return 1; }
	if ( !Q_stricmp ( token, "water"           ) )   { shader.sort = 11.0f; return 1; }
	if ( !Q_stricmp ( token, "corona"          ) )   { shader.sort = 12.0f; return 1; }
	if ( !Q_stricmp ( token, "innerBlend"      ) )   { shader.sort = 13.0f; return 1; }
	if ( !Q_stricmp ( token, "outerBlend"      ) )   { shader.sort = 14.0f; return 1; }
	if ( !Q_stricmp ( token, "blend"           ) )   { shader.sort = 15.0f; return 1; }
	if ( !Q_stricmp ( token, "blend2"          ) )   { shader.sort = 16.0f; return 1; }
	if ( !Q_stricmp ( token, "blend3"          ) )   { shader.sort = 17.0f; return 1; }
	if ( !Q_stricmp ( token, "blend4"          ) )   { shader.sort = 18.0f; return 1; }
	if ( !Q_stricmp ( token, "additive"        ) )   { shader.sort = 19.0f; return 1; }
	if ( !Q_stricmp ( token, "nearest"         ) )   { shader.sort = 22.0f; return 1; }

	sortValue = atof( token );
	shader.sort = (float)sortValue;
	if ( (float)( sortValue ) != 0.0f || token[0] == '0' ) {
		return 1;
	}
	ri.Printf( PRINT_WARNING, "WARNING: bad shader sort '%s'\n", token );
	return 0;
}


void ParseSurfaceParm( char **data_p ) {
	const char *token;
	int index;
	const infoParm_t *entry;
	if ( parseInfo->ungetReady ) {
		parseInfo->ungetReady = qfalse;
		if ( parseInfo->spaceDelimited == qfalse ) {
			token = parseInfo->token;
			goto surface_token;
		}
		*data_p = parseInfo->backup_text;
		parseInfo->lines = parseInfo->backup_lines;
	}
	token = Com_ParseExt( data_p, qfalse );
surface_token:
	entry = infoParms;
	for ( index = 0; entry[index].name; index++ ) {
		if ( !Q_stricmp( token, entry[index].name ) ) {
			shader.surfaceFlags |= entry[index].surfaceFlags;
			return;
		}
	}
}

int ParseShader( char **data_p, int allowTextureName, int imageTrack ) {
	char  *token;
	int    numStages;
	shaderStage_t *stageStore;
	texModInfo_t (*texModStore)[4];
	int    stageActive;
	int    savedFlags;
	int    k;
	float intensity;
	float  a;
	float b;
	double cosB;
	shaderStage_t stage;
	texModInfo_t  stageBundles[8][4];

	numStages = 0;
	token = Com_Parse( data_p );
	if ( *token != '{' ) {
		ri.Printf( PRINT_WARNING, "WARNING: expecting '{', found '%s' instead in shader '%s'\n", token, shader.name );
		return 0;
	}

	stageStore = stages;
	texModStore = texMods[0];

	for ( ;; ) {
		token = Com_Parse( data_p );
		if ( !*token ) {
			ri.Printf( PRINT_WARNING, "WARNING: no concluding '}' in shader %s\n", shader.name );
			return 0;
		}

		if ( *token == '}' )
			break;

		if ( *token == '{' ) {
			savedFlags = shader.flags;
			memset( &stage, 0, sizeof( stage ) );
			for ( k = 0; k < 8; k++ )
				stage.bundle[k].texMods = stageBundles[k];
			if ( !ParseStage( &stage, data_p, allowTextureName, imageTrack, &stageActive ) )
				return 0;
			if ( stageActive ) {
				memcpy( texModStore, stageBundles, sizeof( stageBundles ) );
				memcpy( stageStore, &stage, sizeof( stage ) );
				for ( k = 0; k < 8; k++ )
					stageStore->bundle[k].texMods = texModStore[k];
				stageStore->flags |= SHADER_STAGE_ACTIVE;
				++numStages;
				texModStore += 8;
				stageStore++;
				continue;
			}
			shader.flags = savedFlags;
		} else if ( !Q_stricmpn( token, "qer", 3 ) ) {
			Com_SkipRestOfLine( data_p );
		} else if ( !Q_stricmp( token, "radialNormals" ) ) {
			Com_SkipRestOfLine( data_p );
		} else if ( !Q_stricmp( token, "q3map_sun" ) ) {
			token = Com_ParseOnLine( data_p );
			tr.sunLight[0] = atof( token );
			token = Com_ParseOnLine( data_p );
			tr.sunLight[1] = atof( token );
			token = Com_ParseOnLine( data_p );
			tr.sunLight[2] = atof( token );
			VectorNormalize( tr.sunLight );
			token = Com_ParseOnLine( data_p );
			intensity = atof( token );
			tr.sunLight[0] = tr.sunLight[0] * intensity;
			tr.sunLight[1] = tr.sunLight[1] * intensity;
			tr.sunLight[2] = tr.sunLight[2] * intensity;
			token = Com_ParseOnLine( data_p );
			a = (float)atof( token ) * ( M_PI / 180.0f );
			token = Com_ParseOnLine( data_p );
			b = (float)atof( token ) * ( M_PI / 180.0f );
			cosB = cos( b );
			tr.sunDirection[0] = cos( a ) * cosB;
			tr.sunDirection[1] = sin( a ) * cosB;
			tr.sunDirection[2] = sin( b );
		} else if ( !Q_stricmp( token, "deformVertexes" ) ) {
			ParseDeform( data_p );
		} else if ( !Q_stricmp( token, "tesssize" ) ) {
			Com_SkipRestOfLine( data_p );
		} else if ( !Q_stricmp( token, "clampTime" ) ) {
			token = Com_ParseOnLine( data_p );
			if ( *token )
				shader.clampTime = atof( token );
		} else if ( !Q_stricmpn( token, "q3map", 5 ) ) {
			Com_SkipRestOfLine( data_p );
		} else if ( !Q_stricmp( token, "surfaceParm" ) ) {
			ParseSurfaceParm( data_p );
		} else if ( !Q_stricmp( token, "nomipmaps" ) ) {
			shader.flags |= SHADER_NOMIPMAPS;
		} else if ( !Q_stricmp( token, "nopicmip" ) ) {
			shader.flags |= SHADER_NOPICMIP;
		} else if ( !Q_stricmp( token, "picmip2" ) ) {
			shader.flags |= SHADER_PICMIP2;
		} else if ( !Q_stricmp( token, "polygonOffset" ) ) {
			shader.flags = shader.flags & ~SHADER_POLYGON_OFFSET_BITS | SHADER_POLYGON_OFFSET;
		} else if ( !Q_stricmp( token, "polygonOffset2" ) ) {
			shader.flags = shader.flags & ~SHADER_POLYGON_OFFSET_BITS | SHADER_POLYGON_OFFSET_2;
		} else if ( !Q_stricmp( token, "polygonOffsetConst" ) ) {
			shader.flags = shader.flags & ~SHADER_POLYGON_OFFSET_BITS | SHADER_POLYGON_OFFSET_CONST;
		} else if ( !Q_stricmp( token, "entityMergable" ) ) {
			shader.flags |= SHADER_ENTITY_MERGABLE;
		} else if ( !Q_stricmp( token, "fogParms" ) ) {
			if ( !ParseVector( data_p, 3, shader.fogParms.color ) )
				return 0;
			token = Com_ParseOnLine( data_p );
			if ( !*token ) {
				ri.Printf( PRINT_WARNING, "WARNING: missing parm for 'fogParms' keyword in shader '%s'\n", shader.name );
				continue;
			}
			shader.fogParms.depthForOpaque = atof( token );
			Com_SkipRestOfLine( data_p );
		} else if ( !Q_stricmp( token, "portal" ) ) {
			shader.sort = 1.0f;
			shader.needsFlags |= 2;
		} else if ( !Q_stricmp( token, "skyparms" ) ) {
			ParseSkyParms( data_p, imageTrack );
		} else if ( !Q_stricmp( token, "sunfile" ) ) {
			token = Com_ParseOnLine( data_p );
			if ( !*token ) {
				ri.Printf( PRINT_WARNING, "WARNING: missing sun name for 'sunfile'\n" );
				continue;
			}
			tr.sunName[63] = 0;
			strncpy( tr.sunName, token, sizeof( tr.sunName ) );
			if ( tr.sunName[63] ) {
				ri.Printf( PRINT_WARNING, "WARNING: name '%s' too long for sunfile\n", token );
				tr.sunName[0] = 0;
			}
		} else if ( !Q_stricmp( token, "nofog" ) ) {
			shader.flags |= SHADER_NOFOG;
		} else if ( !Q_stricmp( token, "light" ) ) {
			Com_ParseOnLine( data_p );
		} else if ( !Q_stricmp( token, "cull" ) ) {
			token = Com_ParseOnLine( data_p );
			if ( !*token ) {
				ri.Printf( PRINT_WARNING, "WARNING: missing cull parms in shader '%s'\n", shader.name );
				continue;
			}
			if ( Q_stricmp( token, "none" )
				&& Q_stricmp( token, "twosided" )
				&& Q_stricmp( token, "disable" ) ) {
				if ( Q_stricmp( token, "back" )
					&& Q_stricmp( token, "backside" )
					&& Q_stricmp( token, "backsided" ) ) {
					ri.Printf( PRINT_WARNING, "WARNING: invalid cull parm '%s' in shader '%s'\n", token, shader.name );
				} else {
					shader.cullType = CT_BACK_SIDED;
				}
			} else {
				shader.cullType = CT_TWO_SIDED;
			}
		} else if ( !Q_stricmp( token, "sort" ) ) {
			if ( !ParseSort( data_p ) )
				return 0;
		} else {
			ri.Printf( PRINT_WARNING, "WARNING: unknown general shader parameter '%s' in '%s'\n", token, shader.name );
			return 0;
		}
	}

	if ( numStages || (shader.flags & SHADER_SKY) != 0 ) {
		shader.flags |= SHADER_EXPLICITLY_DEFINED;
		return 1;
	}
	return 0;
}

static void ComputeStageIteratorFunc( void ) {
	shader.optimalStageIteratorFunc = tr.stageIteratorFunc;
	if ( (shader.flags & SHADER_SKY) != 0 )
		shader.optimalStageIteratorFunc = RB_StageIteratorSky;
}

void ComputeHardwareNeeds( void ) {
	int              stage;
	shaderStage_t   *pStage;
	textureBundle_t *bundle;
	int              numBundles;
	int              i;
	int              j;
	int              tcGen;
	int              lightingModes;

	shader.lightingFlags = 0;
	for ( stage = 0; stage < 8; stage++ ) {
		pStage = &(stages)[stage];
		if ( !( pStage->flags & SHADER_STAGE_ACTIVE ) )
			break;

		pStage->flags |= 0x40000;
		switch ( pStage->rgbGen ) {
			case CGEN_IDENTITY_LIGHTING:
			case CGEN_LIGHTING_PRECALC:
			case CGEN_CONST:
				shader.needsFlags |= 0x20000;
				break;
			case CGEN_IDENTITY:
				break;
			case CGEN_LIGHTING_AMBIENT:
				shader.needsFlags |= 0x102;
				pStage->flags |= SHADER_STAGE_LIGHTING_AMBIENT | SHADER_STAGE_NORMAL_ARRAY;
				break;
			case CGEN_LIGHTING_DIFFUSE:
				shader.needsFlags |= 0x102;
				pStage->flags |= SHADER_STAGE_LIGHTING_DIFFUSE | SHADER_STAGE_NORMAL_ARRAY;
				break;
			case CGEN_EXACT_VERTEX:
			case CGEN_VERTEX:
			case CGEN_ONE_MINUS_VERTEX:
				shader.needsFlags |= 0x20000;
				pStage->flags |= SHADER_STAGE_COLOR_ARRAY;
				break;
			default:
				shader.needsFlags |= 0x10020000;
				pStage->flags |= SHADER_STAGE_COLOR_ARRAY;
				break;
		}

		switch ( pStage->alphaGen ) {
			case AGEN_IDENTITY:
			case AGEN_SKIP:
				break;
			case AGEN_CONST:
				shader.needsFlags |= 0x20000;
				break;
			case AGEN_VERTEX:
			case AGEN_ONE_MINUS_VERTEX:
				shader.needsFlags |= 0x20000;
				pStage->flags |= SHADER_STAGE_COLOR_ARRAY;
				break;
			default:
				shader.needsFlags |= 0x10020000;
				pStage->flags |= SHADER_STAGE_COLOR_ARRAY;
				break;
		}

		if ( !( pStage->flags & SHADER_STAGE_COLOR_ARRAY ) ) {
			if ( pStage->rgbGen == CGEN_IDENTITY_LIGHTING ) {
				pStage->constantColor[0] = tr.identityLightByte;
				pStage->constantColor[1] = tr.identityLightByte;
				pStage->constantColor[2] = tr.identityLightByte;
			} else if ( pStage->rgbGen == CGEN_IDENTITY ) {
				pStage->constantColor[0] = 255;
				pStage->constantColor[1] = 255;
				pStage->constantColor[2] = 255;
			}
			if ( pStage->alphaGen == AGEN_IDENTITY || pStage->alphaGen == AGEN_SKIP )
				pStage->constantColor[3] = 255;
		}

		for ( numBundles = 0; numBundles < 8; numBundles++ ) {
			if ( !pStage->bundle[numBundles].textureEnvMode )
				break;
			shader.needsFlags |= 512 << numBundles;
			pStage->flags |= SHADER_STAGE_TEXCOORD_ARRAY0 << numBundles;
		}

		for ( i = 0; i < numBundles; i++ ) {
			bundle = &pStage->bundle[i];
			if ( bundle->numImageAnimations > 1 )
				shader.needsFlags |= 0x80001;
			else
				bundle->numImageAnimations = 0;
			tcGen = bundle->tcGen;
			if ( tcGen <= 0 || tcGen > 3 )
				shader.needsFlags |= 0x100000 << i;
			for ( j = 0; j < bundle->numTexMods; j++ ) {
				switch ( bundle->texMods[j].type ) {
					case 2:
					case 3:
					case 5:
					case 6:
					case 7:
						shader.needsFlags |= 0x100000 << i;
						break;
				}
			}
		}

		shader.lightingFlags |= pStage->flags;
	}

	if ( shader.lightingFlags & SHADER_LIGHTING_ENTITY_MASK ) {
		lightingModes = shader.lightingFlags & SHADER_LIGHTING_ENTITY_MASK;
		if ( lightingModes & (lightingModes - 1) ) {
			ri.Printf(
				PRINT_ALL,
				"WARNING: shader '%s' uses more than one of rgbGen lightingAmbient, lightingDiffuse, and lightingSpecular\n",
				shader.name );
		}
	}

	for ( i = 0; i < shader.numDeforms; i++ ) {
		if ( shader.deforms[i].deformation == 4 )
			shader.needsFlags |= 0x40000;
		else
			shader.needsFlags |= 0x20000000;
	}
}

void CreateDlightStage( void ) {
	shaderStage_t *sourceStage = stages;
	shaderStage_t *dlightStage = &stages[1];
	unsigned int originalStateBits;
	image_t *dlightImage;
	if ( shader.numUnfoggedPasses != 1 )
		return;
	if ( !stages[0].bundle[0].image[0] )
		return;
	if ( !stages[0].bundle[1].image[0] )
		return;
	if ( stages[0].bundle[2].image[0] || stages[0].bundle[0].isLightmap )
		return;
	if ( !stages[0].bundle[1].isLightmap )
		return;
	if ( stages[0].bundle[0].textureEnvMode != GL_MODULATE || stages[0].bundle[1].textureEnvMode != GL_MODULATE )
		return;

	originalStateBits = sourceStage->stateBits;
	originalStateBits &= GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS;
	switch ( originalStateBits ) {
		case 0:
		case GLS_SRCBLEND_ONE | GLS_DSTBLEND_ZERO:
		case GLS_SRCBLEND_ONE | GLS_DSTBLEND_ONE:
		case GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE:
		case GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA:
			dlightImage = tr.dlightImage;
			memcpy( dlightStage, sourceStage, sizeof( *dlightStage ) );
			dlightStage->stateBits &= ~( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS );
			stages[1].bundle[1].image[0] = dlightImage;
			if ( (originalStateBits & GLS_SRCBLEND_BITS) == GLS_SRCBLEND_SRC_ALPHA )
				dlightStage->stateBits |= GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE;
			else
				dlightStage->stateBits |= GLS_SRCBLEND_ONE | GLS_DSTBLEND_ONE;
			dlightStage->flags |= SHADER_STAGE_PER_LIGHT;
			shader.lightingFlags |= dlightStage->flags;
			shader.numUnfoggedPasses = 2;
			break;
		default:
			break;
	}
}

int CollapseMultitexture( void ) {
	unsigned int abits, bbits;
	unsigned int i;
	int stageIndex;
	int numBundles[2];
	textureBundle_t tmpBundle;
	static const collapse_t tr_collapseRules[9] = {
			{ 0x00, 0x31, 0x2100, 0x00 },
			{ 0x00, 0x13, 0x2100, 0x00 },
			{ 0x13, 0x13, 0x2100, 0x13 },
			{ 0x31, 0x13, 0x2100, 0x13 },
			{ 0x13, 0x31, 0x2100, 0x13 },
			{ 0x31, 0x31, 0x2100, 0x13 },
			{ 0x00, 0x22, 0x0104, 0x00 },
			{ 0x22, 0x22, 0x0104, 0x22 },
			{ 0x00, 0x65, 0x2101, 0x00 }
	};

	if ( !qgls_ActiveTextureARB )
		return 0;
	if ( (stages[0].flags & SHADER_STAGE_ACTIVE) == 0 )
		return 0;
	if ( (stages[1].flags & SHADER_STAGE_ACTIVE) == 0 )
		return 0;
	abits = stages[0].stateBits;
	bbits = stages[1].stateBits;
	if ( ((abits ^ bbits) & 0xFFFFFE00u) != 0 )
		return 0;

	/* count each stage's bundles */
	for ( stageIndex = 0; stageIndex < 2; stageIndex++ ) {
		for ( numBundles[stageIndex] = 0;
		      stages[stageIndex].bundle[numBundles[stageIndex]].textureEnvMode;
		      numBundles[stageIndex]++ )
			;
	}

	if ( numBundles[1] != 1 )
		return 0;
	if ( numBundles[0] + 1 > glConfig.maxActiveTextures )
		return 0;

	abits &= GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS;
	bbits &= GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS;
	i = 0;
	do {
		if ( abits == tr_collapseRules[i].blendA
			&& bbits == tr_collapseRules[i].blendB )
			break;
		++i;
	} while ( i < 9 );
	if ( i == 9 )
		return 0;

	/* GL_ADD is a separate extension, and an add collapse can only have identity
	   colors */
	if ( tr_collapseRules[i].multitextureEnv == GL_ADD && !glConfig.textureEnvAddAvailable )
		return 0;
	if ( tr_collapseRules[i].multitextureEnv == GL_ADD && stages[0].rgbGen != CGEN_IDENTITY )
		return 0;
	/* different color/alpha gens collapse only into a modulate with an identity
	   second stage */
	if ( stages[0].rgbGen != stages[1].rgbGen
		|| stages[0].alphaGen != stages[1].alphaGen ) {
		if ( tr_collapseRules[i].multitextureEnv != GL_MODULATE
			|| stages[1].rgbGen != CGEN_IDENTITY
			|| (stages[1].alphaGen != AGEN_IDENTITY && stages[1].alphaGen != AGEN_SKIP) )
			return 0;
	}
	if ( stages[0].rgbGen == CGEN_WAVEFORM && memcmp( &stages[0].rgbWave, &stages[1].rgbWave, sizeof( stages[0].rgbWave ) ) )
		return 0;
	if ( stages[0].alphaGen == AGEN_WAVEFORM && memcmp( &stages[0].alphaWave, &stages[1].alphaWave, sizeof( stages[0].alphaWave ) ) )
		return 0;

	if ( numBundles[0] == 1 && stages[0].bundle[0].isLightmap ) {
		memcpy( &tmpBundle, &stages[0].bundle[0], sizeof( tmpBundle ) );
		memcpy( &stages[0].bundle[0], &stages[1].bundle[0], sizeof( textureBundle_t ) );
		memcpy( &stages[0].bundle[1], &tmpBundle, sizeof( tmpBundle ) );
	} else {
		memcpy( &stages[0].bundle[numBundles[0]], &stages[1].bundle[0], sizeof( textureBundle_t ) );
	}
	stages[0].bundle[numBundles[0]].textureEnvMode = tr_collapseRules[i].multitextureEnv;
	stages[0].stateBits &= ~( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS );
	stages[0].stateBits |= tr_collapseRules[i].multitextureBlend;
	memmove( &stages[1], &stages[2], 6 * sizeof( stages[0] ) );
	memset( &stages[7], 0, sizeof( stages[0] ) );
	return 1;
}

void SortNewShader( void ) {
	shader_t *newShader;
	float newSort;
	shaderStage_t *newSub;
	unsigned int newSubASort;
	unsigned int newSubBSort;
	image_t *subA, *subB;
	int i;
	shader_t *cur;
	shaderStage_t *curSub;

	newShader = tr.shaders[tr.numShaders - 1];
	newSort = newShader->sort;
	newSub = newShader->stages[0];
	newSubASort = 0;
	newSubBSort = 0;
	if ( newSub ) {
		subA = newSub->bundle[0].image[0];
		if ( subA )
			newSubASort = subA->texnum;
		subB = newSub->bundle[1].image[0];
		if ( subB )
			newSubBSort = subB->texnum;
	}
	for ( i = tr.numShaders - 2; i >= 0; --i ) {
		cur = tr.sortedShaders[i];
		if ( cur->sort < newSort )
			break;
		if ( cur->sort == newSort ) {
			curSub = cur->stages[0];
			if ( curSub ) {
				int useSecond = 1;
				image_t *sub = curSub->bundle[0].image[0];
				if ( sub ) {
					unsigned int curSubASort = sub->texnum;
					if ( curSubASort < newSubASort )
						break;
					if ( curSubASort != newSubASort )
						useSecond = 0;
				}
				if ( useSecond ) {
					sub = curSub->bundle[1].image[0];
					if ( sub && sub->texnum <= newSubBSort )
						break;
				}
			}
		}
		tr.sortedShaders[i + 1] = cur;
		++cur->sortedIndex;
	}
	newShader->sortedIndex = i + 1;
	tr.sortedShaders[i + 1] = newShader;
}

shader_t *GeneratePermanentShader( void ) {
	shader_t *newShader;
	int  stageIndex;
	int  bundleIndex;
	int tcModBytes;
	int  hashValue;

	if ( tr.numShaders == MAX_SHADERS ) {
		ri.Printf( PRINT_WARNING, "WARNING: GeneratePermanentShader - MAX_SHADERS hit\n" );
		UpdateDelayLoadImagesForShader( &shader, 1 );
		return tr.defaultShader;
	}

	newShader = (shader_t *)ri.Hunk_Alloc( sizeof( *newShader ) );
	memcpy( newShader, &shader, sizeof( shader ) );
	tr.shaders[tr.numShaders] = newShader;
	newShader->index = tr.numShaders;
	tr.sortedShaders[tr.numShaders] = newShader;
	newShader->sortedIndex = tr.numShaders++;

	for ( stageIndex = 0; stageIndex < newShader->numUnfoggedPasses; stageIndex++ ) {
		if ( ( stages[stageIndex].flags & SHADER_STAGE_ACTIVE ) == 0 ) {
			newShader->stages[stageIndex] = 0;
			break;
		}
		newShader->stages[stageIndex] = (shaderStage_t *)ri.Hunk_Alloc( sizeof( shaderStage_t ) );
		memcpy( newShader->stages[stageIndex], &stages[stageIndex], sizeof( stages[stageIndex] ) );
		for ( bundleIndex = 0; bundleIndex < 8; bundleIndex++ ) {
			if ( !newShader->stages[stageIndex]->bundle[bundleIndex].numTexMods )
				newShader->stages[stageIndex]->bundle[bundleIndex].texMods = 0;
			else {
				tcModBytes = (int)sizeof( texModInfo_t ) * newShader->stages[stageIndex]->bundle[bundleIndex].numTexMods;
				newShader->stages[stageIndex]->bundle[bundleIndex].texMods = ri.Hunk_Alloc( tcModBytes );
				memcpy( newShader->stages[stageIndex]->bundle[bundleIndex].texMods,
				        stages[stageIndex].bundle[bundleIndex].texMods, tcModBytes );
			}
		}
	}
	UpdateDelayLoadImagesForShader( newShader, !MergableShader( newShader ) );
	SortNewShader();
	hashValue = generateHashValue( newShader->name );
	newShader->next = hashTable[hashValue];
	hashTable[hashValue] = newShader;
	return newShader;
}

shader_t *FinishShader( void ) {
	shader_t      *shaderDefinition = &shader;
	shaderStage_t *firstStage = stages;
	shaderStage_t *pStage;
	int            stage, i, j;
	qboolean       hasLightmapStage;
	int            stateBits;

	hasLightmapStage = qfalse;

	//
	// set sky stuff appropriate
	//
	if ( (shader.flags & SHADER_SKY) != 0 )
		shaderDefinition->sort = 2.0f;

	//
	// set polygon offset
	//
	if ( (shader.flags & SHADER_POLYGON_OFFSET_BITS) != 0 && shaderDefinition->sort == 0.0f )
		shaderDefinition->sort = 6.0f;

	//
	// set appropriate stage information
	//
	for ( stage = 0; stage < 8; stage++ ) {
		pStage = &firstStage[stage];

		if ( !(pStage->flags & SHADER_STAGE_ACTIVE) )
			break;

		//
		// ditch this stage if it's detail and detail textures are disabled
		//
		if ( (pStage->flags & SHADER_STAGE_DETAIL) && !r_detailTextures->integer ) {
			if ( stage < 7 ) {
				memmove( pStage, pStage + 1, sizeof( *pStage ) * ( 8 - stage - 1 ) );
				// kill the last stage, since it's now a duplicate
				for ( i = 7; i > stage; i-- ) {
					if ( firstStage[i].flags & SHADER_STAGE_ACTIVE ) {
						memset( &firstStage[i], 0, sizeof( *pStage ) );
						break;
					}
				}
				stage--;    // the next stage is now the current stage, so check it again
			} else {
				memset( pStage, 0, sizeof( *pStage ) );
			}
			continue;
		}

		for ( i = 0; i < 8; i++ ) {
			// check for missing and mismatched images
			for ( j = 0; j < pStage->bundle[i].numImageAnimations; j++ ) {
				if ( !pStage->bundle[i].image[j] ) {
					ri.Printf( PRINT_WARNING, "Shader %s has a missing image\n", shader.name );
					pStage->flags &= ~SHADER_STAGE_ACTIVE;
					goto nextStage;
				}
				if ( pStage->bundle[i].image[j]->target != pStage->bundle[i].image[0]->target ) {
					ri.Printf( PRINT_WARNING, "Shader %s has non-uniform image types in an animMap\n", shader.name );
					pStage->flags &= ~SHADER_STAGE_ACTIVE;
					goto nextStage;
				}
			}

			//
			// default texture coordinate generation
			//
			if ( pStage->bundle[i].isLightmap ) {
				if ( !pStage->bundle[i].tcGen )
					pStage->bundle[i].tcGen = TCGEN_LIGHTMAP;
				hasLightmapStage = qtrue;
			} else if ( pStage->bundle[i].image[0] && pStage->bundle[i].image[0]->target == GL_TEXTURE_CUBE_MAP_ARB ) {
				if ( !pStage->bundle[i].tcGen )
					pStage->bundle[i].tcGen = TCGEN_REFLECTION;
			} else if ( !pStage->bundle[i].tcGen ) {
				pStage->bundle[i].tcGen = TCGEN_TEXTURE;
			}
		}

		if ( (shader.flags & SHADER_POLYGON_OFFSET_2) != 0 )
			pStage->stateBits |= GLS_POLYGON_OFFSET_2;
		else if ( (shader.flags & SHADER_POLYGON_OFFSET) != 0 )
			pStage->stateBits |= GLS_POLYGON_OFFSET;
		else if ( (shader.flags & SHADER_POLYGON_OFFSET_CONST) != 0 )
			pStage->stateBits |= GLS_POLYGON_OFFSET_CONST;
		if ( (shader.flags & SHADER_NOFOG) == 0 || (pStage->flags & SHADER_STAGE_FOG) != 0 )
			pStage->stateBits |= GLS_FOG;
		stateBits = pStage->stateBits;
		if ( (stateBits & GLS_ATEST_BITS) == 0 && ((stateBits & ( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS )) == ( GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE ) || (stateBits & ( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS )) == ( GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA )) )
			pStage->stateBits = stateBits | 0x10000000;

		//
		// determine sort order
		//
		stateBits = pStage->stateBits;
		if ( (unsigned char)stateBits ) {
			if ( (unsigned char)stages[0].stateBits ) {
				// don't screw with sort order if this is a portal or environment
				if ( shaderDefinition->sort == 0.0f ) {
					// see through item, like a grill or grate
					if ( (stateBits & GLS_DEPTHMASK_TRUE) != 0 ) {
						shaderDefinition->sort = 7.0f;
					} else {
						shaderDefinition->sort = 19.0f;
						if ( (stages[0].stateBits & GLS_DSTBLEND_BITS) != GLS_DSTBLEND_ONE )
							shaderDefinition->sort = 15.0f;
					}
				}
			}
		}
nextStage:
		;
	}

	// there are times when you will need to manually apply a sort to
	// opaque alpha tested shaders that have later blend passes
	if ( shaderDefinition->sort == 0.0f )
		shaderDefinition->sort = 5.0f;

	//
	// look for multitexture potential
	//
	for ( ; stage > 1; --stage ) {
		if ( !CollapseMultitexture() )
			break;
	}

	if ( shader.lightmapIndex >= 0 && !hasLightmapStage ) {
		ri.Printf( PRINT_DEVELOPER, "WARNING: shader '%s' has lightmap but no lightmap stage!\n", shader.name );
		shader.lightmapIndex = -1;
	}

	//
	// compute number of passes
	//
	shader.numUnfoggedPasses = stage;

	// fogonly shaders don't have any normal passes
	if ( !stage )
		shaderDefinition->sort = 9.0f;

	if ( !(shader.lightingFlags & SHADER_LIGHTING_PER_ENTITY) )
		CreateDlightStage();
	ComputeHardwareNeeds();

	// determine which stage iterator function is appropriate
	ComputeStageIteratorFunc();

	return GeneratePermanentShader();
}

char *FindShaderInShaderText( const char *shadername ) {
	int h;
	shaderStringPointer_t *node;
	char *p;
	char *token;
	if ( !s_shaderText )
			return 0;
	h = (unsigned short)generateHashValue( (char *)shadername );
	node = &shaderChecksumLookup[h];
	while ( node ) {
			if ( !node->pStr )
					return 0;
			p = node->pStr;
		if ( parseInfo->ungetReady ) {
			parseInfo->ungetReady = qfalse;
			p = parseInfo->backup_text;
			parseInfo->lines = parseInfo->backup_lines;
		}
		token = Com_ParseExt( &p, qtrue );

		if ( token[0] && shadername
		     && !Q_stricmp( token, shadername ) ) {
			return p;
		}

			node = node->next;
	}
	return 0;
}

shader_t *R_FindShaderByName( const char *name ) {
	char strippedName[MAX_QPATH];
	shader_t *sh;

	if ( !name || !*name )
		return tr.defaultShader;

	Com_StripExtension( name, strippedName );

	for ( sh = hashTable[ generateHashValue( strippedName ) ]; sh; sh = sh->next ) {
		if ( !Q_stricmp( sh->name, strippedName ) )
			return sh;
	}
	return tr.defaultShader;
}

shader_t *R_LoadShaderType( const char *name, int lightmapIndex, int context ) {
	char *fileData;
	char *parsePtr;
	char fileName[MAX_QPATH];
	strcpy( fileName, "shadertypes/" );
	if ( strlen( name + 1 ) + 17 >= 0x40 ) {
		ri.Printf( PRINT_WARNING, "WARNING: shader type '%s' is too long\n", name );
		return 0;
	}
	strcat( fileName, name + 1 );
	strcat( fileName, ".stype" );
	if ( ri.FS_ReadFile( fileName, &fileData ) < 0 ) {
		ri.Printf( PRINT_WARNING, "WARNING: could not read shader type file '%s'\n", fileName );
		return 0;
	}
	parsePtr = fileData;
	if ( !ParseShader( &parsePtr, 1, context ) ) {
		ri.FS_FreeFile( fileData );
		ri.Error( ERR_DROP, "\x15" "ERROR: invalid shader type in file '%s'\n", fileName );
		return 0;
	}
	ri.FS_FreeFile( fileData );
	strcpy( shader.name, name );
	return FinishShader();
}

shader_t *ShaderFromShaderType( char *name, int lightmapIndex, int context ) {
	char       *atSign;
	char        c;
	char       *lastSlash;
	char       *scan;
	size_t      segLen;
	unsigned int prefixLen;
	shader_t   *foundShader;
	int         bundleIndex;
	int         imgIndex;
	image_t    *image;
	image_t    *instance;
	const char *usage;
	int         passIndex;
	char        typeName[MAX_QPATH];

	atSign = strrchr( name, '@' );
	c = *name;
	lastSlash = name;
	if ( *name ) {
		scan = name;
		do {
			if ( c == '/' || c == '\\' )
				lastSlash = scan;
			c = *++scan;
		} while ( c );
	}
	if ( lastSlash > atSign ) {
		ri.Printf( PRINT_WARNING, "WARNING: found '/' or '\\' after '@' in shader '%s'\n", name );
		return 0;
	}
	lastSlash++;
	segLen = atSign - lastSlash;
	typeName[0] = '@';
	if ( lightmapIndex == -1 ) {
		memcpy( &typeName[1], "model/", 7 );
	} else if ( lightmapIndex == -4 ) {
		memcpy( &typeName[1], "2d/", 4 );
	} else if ( lightmapIndex == -2 || lightmapIndex >= 0 ) {
		memcpy( &typeName[1], "world/", 7 );
	} else {
		ri.Error( ERR_DROP, "\x15" "Bad lightmap index %i loading shader %s\n", lightmapIndex, name );
	}
	prefixLen = strlen( typeName );
	if ( prefixLen + segLen >= 0x40 ) {
		ri.Printf( PRINT_WARNING, "WARNING: shader type in '%s' is too long\n", name );
		return 0;
	}
	{
		strncpy( typeName + prefixLen, lastSlash, segLen );
		typeName[prefixLen + segLen] = 0;
		foundShader = R_FindShaderByName( typeName );
		if ( foundShader != tr.defaultShader || (foundShader = R_LoadShaderType( typeName, lightmapIndex, context )) != 0 ) {
			memcpy( &shader, foundShader, sizeof( shader ) );
			for ( passIndex = 0; passIndex < shader.numUnfoggedPasses; passIndex++ ) {
				memcpy( &stages[passIndex], foundShader->stages[passIndex], sizeof( stages[passIndex] ) );
				for ( bundleIndex = 0; bundleIndex < 8; bundleIndex++ ) {
					imgIndex = stages[passIndex].bundle[bundleIndex].numImageAnimations - 1;
					if ( imgIndex < 0 )
						imgIndex = 0;
					do {
						image = stages[passIndex].bundle[bundleIndex].image[imgIndex];
						if ( image && image->imageTrack == 10 ) {
							instance = R_FindImageInstance( name, context, (char *)image, tr.delayedImageGroup == 0, 0 );
							stages[passIndex].bundle[bundleIndex].image[imgIndex] = instance;
							if ( !instance ) {
								ri.Printf( PRINT_WARNING, "WARNING: shadertype '%s' couldn't load image for '%s'\n", typeName, name );
								return 0;
							}
						} else if ( shader.lightmapIndex >= 0 && image == tr.lightmaps[shader.lightmapIndex] ) {
							if ( lightmapIndex < 0 ) {
								if ( lightmapIndex == -1 )
									usage = "used as a model skin";
								else if ( lightmapIndex == -2 )
									usage = "not used as a world shader";
								else if ( lightmapIndex == -3 )
									usage = "used as a vertex-lit surface";
								else if ( lightmapIndex == -4 )
									usage = "used as a 2D image";
								else
									usage = "used some other way";
								ri.Printf(
									PRINT_WARNING,
									"WARNING: shader type '%s' is a world shader type, but '%s' is %s\n",
									typeName,
									name,
									usage );
								return 0;
							}
							stages[passIndex].bundle[bundleIndex].image[imgIndex] = tr.lightmaps[lightmapIndex];
						}
						--imgIndex;
					} while ( imgIndex > 0 );
				}
			}
			strcpy( shader.name, name );
			shader.lightmapIndex = lightmapIndex;
			return GeneratePermanentShader();
		}
		return 0;
	}
}

void R_BuildShaderFromImage( image_t *image, int lightmapIndex ) {
	if ( lightmapIndex == -1 ) {
		/* dynamic colors at vertexes */
		shader.flags = 0;
		shader.needsFlags = 16;
		stages[0].bundle[0].image[0] = image;
		stages[0].bundle[0].texCoordComponentCount = 2;
		stages[0].bundle[0].textureEnvMode = GL_MODULATE;
		stages[0].flags = SHADER_STAGE_ACTIVE;
		stages[0].rgbGen = CGEN_LIGHTING_DIFFUSE;
		stages[0].alphaGen = AGEN_SKIP;
		stages[0].stateBits = GLS_DEPTHMASK_TRUE | GLS_LIGHTING;
	} else if ( lightmapIndex == -3 ) {
		/* explicit colors at vertexes */
		shader.flags = 0;
		shader.needsFlags = 131152;
		stages[0].bundle[0].image[0] = image;
		stages[0].bundle[0].texCoordComponentCount = 2;
		stages[0].bundle[0].textureEnvMode = GL_MODULATE;
		stages[0].flags = SHADER_STAGE_ACTIVE;
		stages[0].rgbGen = CGEN_EXACT_VERTEX;
		stages[0].alphaGen = AGEN_SKIP;
		stages[0].stateBits = GLS_DEPTHMASK_TRUE;
	} else if ( lightmapIndex == -4 ) {
		/* GUI elements */
		shader.flags = 0;
		shader.needsFlags = 131152;
		stages[0].bundle[0].image[0] = image;
		stages[0].bundle[0].texCoordComponentCount = 2;
		stages[0].bundle[0].textureEnvMode = GL_MODULATE;
		stages[0].flags = SHADER_STAGE_ACTIVE;
		stages[0].rgbGen = CGEN_VERTEX;
		stages[0].alphaGen = AGEN_VERTEX;
		stages[0].stateBits = GLS_DEPTHTEST_DISABLE | GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA;
		shader.cullType = CT_TWO_SIDED;
	} else if ( lightmapIndex == -2 ) {
		/* fullbright level */
		shader.flags = 0;
		shader.needsFlags = 48;
		stages[0].bundle[0].image[0] = tr.identityLightImage;
		stages[0].bundle[0].texCoordComponentCount = 2;
		stages[0].bundle[0].textureEnvMode = GL_MODULATE;
		stages[0].flags = SHADER_STAGE_ACTIVE;
		stages[0].rgbGen = CGEN_IDENTITY_LIGHTING;
		stages[0].stateBits = GLS_DEPTHMASK_TRUE;
		stages[1].bundle[0].image[0] = image;
		stages[1].bundle[0].texCoordComponentCount = 2;
		stages[1].bundle[0].textureEnvMode = GL_MODULATE;
		stages[1].flags = SHADER_STAGE_ACTIVE;
		stages[1].rgbGen = CGEN_IDENTITY;
		stages[0].alphaGen = AGEN_SKIP;
		stages[1].stateBits |= GLS_SRCBLEND_DST_COLOR | GLS_DSTBLEND_ZERO;
	} else {
		/* two pass lightmap */
		shader.flags = 0;
		shader.needsFlags = 48;
		stages[0].bundle[0].image[0] = tr.lightmaps[lightmapIndex];
		stages[0].bundle[0].texCoordComponentCount = 2;
		stages[0].bundle[0].textureEnvMode = GL_MODULATE;
		stages[0].bundle[0].isLightmap = 1;
		stages[0].flags = SHADER_STAGE_ACTIVE;
		stages[0].rgbGen = CGEN_IDENTITY;
		stages[0].stateBits = GLS_DEPTHMASK_TRUE;
		stages[1].bundle[0].image[0] = image;
		stages[1].bundle[0].texCoordComponentCount = 2;
		stages[1].bundle[0].textureEnvMode = GL_MODULATE;
		stages[1].flags = SHADER_STAGE_ACTIVE;
		stages[1].rgbGen = CGEN_IDENTITY;
		stages[0].alphaGen = AGEN_SKIP;
		stages[1].stateBits |= GLS_SRCBLEND_DST_COLOR | GLS_DSTBLEND_ZERO;
	}
}

shader_t *R_FindShader( const char *name, int lightmapIndex, int mipmap, int imageTrack ) {
	const char *in;
	char nameCharacter;
	char       *dst;
	shader_t *sh;
	int         stage;
	int         bundle;
	shader_t   *typeShader;
	image_t    *image;
	int         imageFlags;
	char       *shaderText;
	char        strippedName[MAX_QPATH];
	char        fileName[MAX_QPATH];

	nameCharacter = *name;
	if ( !nameCharacter )
		return tr.defaultShader;
	if ( lightmapIndex >= 0 && lightmapIndex >= tr.numLightmaps )
		lightmapIndex = -2;
	in = name;
	dst = strippedName;
	while ( nameCharacter && nameCharacter != '.' ) {
		*dst++ = nameCharacter;
		nameCharacter = *++in;
	}
	*dst = 0;

	for ( sh = hashTable[generateHashValue( strippedName )]; sh; sh = sh->next ) {
		if ( (sh->lightmapIndex == lightmapIndex || (sh->lightmapIndex == -1 && lightmapIndex >= 0 && imageTrack == 9))
		     && !Q_stricmp( sh->name, strippedName ) ) {
			UpdateDelayLoadImagesForShader( sh, 0 );
			return sh;
		}
	}


	R_SyncRenderThread();
	memset( &shader, 0, sizeof( shader ) );
	memset( stages, 0, sizeof( stages ) );
	Q_strncpyz( shader.name, strippedName, 64 );
	shader.lightmapIndex = lightmapIndex;
	if ( lightmapIndex == -1 )
		shader.flags = SHADER_PICMIP2;
	for ( stage = 0; stage < 8; stage++ )
		for ( bundle = 0; bundle < 8; bundle++ )
			stages[stage].bundle[bundle].texMods = texMods[stage][bundle];
	if ( strrchr( strippedName, '@' ) ) {
		typeShader = ShaderFromShaderType( strippedName, lightmapIndex, imageTrack );
		if ( typeShader )
			return typeShader;
		return tr.defaultShader;
	}
	shaderText = FindShaderInShaderText( strippedName );
	if ( shaderText ) {
		if ( r_printShaders->integer )
			ri.Printf( PRINT_ALL, "*SHADER* %s\n", name );
		if ( !ParseShader( &shaderText, 0, imageTrack ) ) {
			shader.flags = SHADER_DEFAULTED | SHADER_EXPLICITLY_DEFINED;
			shader.needsFlags = 16;
		}
		return FinishShader();
	}
	if ( !r_graymap->integer || shader.lightmapIndex == -4 || shader.lightmapIndex == -2 ) {
		imageFlags = mipmap != 0 ? 3 : 48;
		if ( tr.delayedImageGroup ) {
			if ( shader.lightmapIndex == -1 )
				imageFlags &= ~0x80;
		}
		Q_strncpyz( fileName, name, 64 );
		Com_DefaultExtension( fileName, 0x40, ".tga" );
		image = R_FindImageFile( fileName, GL_TEXTURE_2D, imageFlags, imageTrack, 0, 1.0 );
		if ( !image ) {
			ri.Printf( PRINT_DEVELOPER, "Couldn't find image for shader %s\n", name );
			shader.flags |= SHADER_DEFAULTED;
			return FinishShader();
		}
	} else {
		image = tr.grayImage;
	}
	R_BuildShaderFromImage( image, lightmapIndex );
	return FinishShader();
}

int R_RegisterShaderFromImage( char *name, int lightmapIndex, image_t *image ) {
	shader_t *sh;
	int      stage;
	int      bundle;

	sh = hashTable[generateHashValue( name )];
	while ( sh ) {
		if ( (sh->lightmapIndex == lightmapIndex || (sh->flags & SHADER_DEFAULTED) != 0)
		     && !Q_stricmp( sh->name, name ) ) {
			UpdateDelayLoadImagesForShader( sh, 0 );
			return sh->index;
		}
		sh = sh->next;
	}


	R_SyncRenderThread();
	Com_Memset( &shader, 0, sizeof( shader ) );
	Com_Memset( stages, 0, 0x3440u );
	strncpy( shader.name, name, sizeof( shader.name ) - 1 );
	shader.name[63] = 0;
	shader.lightmapIndex = lightmapIndex;
	for ( stage = 0; stage < 8; stage++ )
		for ( bundle = 0; bundle < 8; bundle++ )
			stages[stage].bundle[bundle].texMods = texMods[stage][bundle];
	R_BuildShaderFromImage( image, lightmapIndex );
	return FinishShader()->index;
}

int RE_RegisterShaderLightMap( char *name, int lightmapIndex, int imageTrack ) {
	shader_t *shader;

	if ( strlen( name ) >= 0x40 ) {
		Com_Printf( "Shader name exceeds MAX_QPATH\n" );
		return 0;
	}
	shader = R_FindShader( name, lightmapIndex, 1, imageTrack );
	if ( (shader->flags & SHADER_DEFAULTED) != 0 )
		return 0;
	return shader->index;
}

qhandle_t RE_RegisterShader( const char *name, int imageTrack ) {
	shader_t *shader;

	if ( !tr.registered )
		return 0;
	if ( strlen( name ) >= 0x40 ) {
		Com_Printf( "Shader name exceeds MAX_QPATH\n" );
		return 0;
	}
	shader = R_FindShader( name, -4, 1, imageTrack );
	if ( (shader->flags & SHADER_DEFAULTED) != 0 )
		return 0;
	return shader->index;
}

qhandle_t RE_RegisterShaderNoMip( const char *name, int imageTrack ) {
	shader_t *shader;

	if ( !tr.registered )
		return 0;
	if ( strlen( name ) >= 0x40 ) {
		Com_Printf( "Shader name exceeds MAX_QPATH\n" );
		return 0;
	}
	shader = R_FindShader( name, -4, 0, imageTrack );
	if ( (shader->flags & SHADER_DEFAULTED) != 0 )
		return 0;
	return shader->index;
}

int R_CanOptimizeStaticModelStage( const shaderStage_t *stage, const shaderStage_t *refStage ) {
	int stageType;
	int stageGen;

	if ( stage->bundle[0].numTexMods )
		return 0;
	stageType = stage->rgbGen;
	switch ( stageType ) {
		case 1:
		case 2:
		case 10:
		case 11:
		case 12:
			stageGen = stage->alphaGen;
			if ( stageGen < 0
				|| stageGen > 1 && stageGen != 9
				|| refStage
				&& ( stageType != refStage->rgbGen
					|| stageType == 12
					&& ( stage->constantColor[0] != refStage->constantColor[0]
			      || stage->constantColor[1] != refStage->constantColor[1]
			      || stage->constantColor[2] != refStage->constantColor[2] )
					|| stageGen != refStage->alphaGen
					|| stageGen == 9 && stage->constantColor[3] != refStage->constantColor[3] ) ) {
				return 0;
			}
			return 1;
		default:
			return 0;
	}
}

void CloneShader( const shader_t *source ) {
	int stageIndex;

	memcpy( &shader, source, sizeof( shader ) );
	memset( stages, 0, sizeof( stages ) );
	for ( stageIndex = 0; stageIndex < source->numUnfoggedPasses; stageIndex++ ) {
		shader.stages[stageIndex] = &stages[stageIndex];
		memcpy( &stages[stageIndex], source->stages[stageIndex], sizeof( stages[stageIndex] ) );
	}
}

shader_t *R_CacheableStaticModelShader( shader_t *sourceShader ) {
	int flags;
	shader_t *result;
	int count;
	int i;
	char c;
	int stageIndex;
	char name[68];

	if ( sourceShader->numDeforms )
		return 0;
	if ( sourceShader->lightingFlags & SHADER_LIGHTING_PER_ENTITY )
		return 0;
	flags = sourceShader->needsFlags;
	if ( (flags & 0x3FF5FD00) != 0 && (flags & 0x3FF7FC00) != 0 )
		return 0;
	if ( !sourceShader->numUnfoggedPasses )
		return 0;
	if ( !R_CanOptimizeStaticModelStage( sourceShader->stages[0], 0 ) )
		return 0;
	for ( count = 1; count < sourceShader->numUnfoggedPasses; count++ ) {
		if ( !R_CanOptimizeStaticModelStage( sourceShader->stages[count], sourceShader->stages[0] ) )
			return 0;
	}
	name[0] = 63;
	strcpy( &name[1], sourceShader->name );
	result = R_FindShaderByName( name );
	if ( result == tr.defaultShader ) {
		CloneShader( sourceShader );
		i = 0;
		do {
			c = name[i];
			shader.name[i++] = c;
		} while ( c );
		shader.lightingFlags &= ~SHADER_LIGHTING_ENTITY_MASK;
		shader.flags |= SHADER_ENTITY_MERGABLE;
		shader.optimizedBackend = tr.cachedStaticModelSurfaceType;
		for ( stageIndex = 0; stageIndex < sourceShader->numUnfoggedPasses; stageIndex++ ) {
			stages[stageIndex].flags &= ~( SHADER_STAGE_LIGHTING_AMBIENT | SHADER_STAGE_LIGHTING_DIFFUSE );
			stages[stageIndex].stateBits &= ~GLS_LIGHTING;
		}
		return GeneratePermanentShader();
	}
	return result;
}

void R_MergeShaderList( shader_t **shaders, int count, int sheetIndex ) {
	shader_t *mergedShader;
	int stageIdx;
	shaderStage_t **stagePtr;
	unsigned int bundleIdx;
	textureBundle_t *bundle;
	int i;
	image_t *oldImage;
	image_t *newImage;

	if ( count == 1 ) {
		mergedShader = *shaders;
	} else {
		CloneShader( *shaders );
		sprintf( shader.name, "*sheet%03i", sheetIndex );
		mergedShader = GeneratePermanentShader();
		if ( mergedShader == tr.defaultShader ) {
			ri.Printf( PRINT_WARNING, "WARNING: too many shaders after building texture sheets\n" );
			return;
		}
	}
	mergedShader->flags &= ~0x800;
	oldImage = (*shaders)->mergeImage;
	newImage = oldImage->link.textureSheet;
	stageIdx = 0;
	if ( mergedShader->numUnfoggedPasses > 0 ) {
		stagePtr = mergedShader->stages;
		do {
			bundleIdx = 0;
			bundle = ( *stagePtr )->bundle;
			do {
				if ( !bundle->image[0] )
					break;
				if ( bundle->image[0] == oldImage )
					bundle->image[0] = newImage;
				++bundleIdx;
				++bundle;
			} while ( bundleIdx < 8 );
			++stageIdx;
			++stagePtr;
		} while ( stageIdx < mergedShader->numUnfoggedPasses );
	}
	if ( r_debugOptTex->integer )
		ri.Printf( PRINT_ALL, "merging %i shader(s):\n", count );
	for ( i = 0; i < count; ++i ) {
		if ( r_debugOptTex->integer )
			ri.Printf( PRINT_ALL, "-> %s\n", shaders[i]->name );
		shaders[i]->flags |= 0x1000;
		shaders[i]->remappedShader = mergedShader;
	}
}

int compare_mergable_shaders( const void *a, const void *b ) {
	shader_t *shaderA;
	shader_t *shaderB;
	int result;

	shaderA = *(shader_t **)a;
	shaderB = *(shader_t **)b;
	result = shaderA->mergeImage->link.textureSheet - shaderB->mergeImage->link.textureSheet;
	if ( !result )
		result = CompareMergableShaders( shaderB, shaderA, shaderA->mergeImage, shaderB->mergeImage );
	return result;
}

void R_MergeShadersForImageSheets( void ) {
	shader_t *shaderList[4096];
	int numCollected;
	int i;
	shader_t *shader;
	int flags;
	int sheetIndex;
	int groupStart;
	int groupEnd;

	numCollected = 0;
	for ( i = 0; i < tr.numShaders; ++i ) {
		shader = tr.shaders[i];
		flags = shader->flags;
		if ( (flags & SHADER_DELAYED_IMAGES) != 0 ) {
			shader->flags = flags & ~SHADER_DELAYED_IMAGES;
			shader = tr.shaders[i];
			if ( !shader->mergeImage->link.textureSheet )
				shader->mergeImage = 0;
			else
				shaderList[numCollected++] = shader;
		}
	}
	sheetIndex = 0;
	qsort_m( shaderList, numCollected, sizeof( shaderList[0] ), compare_mergable_shaders );
	for ( groupStart = 0; groupStart < numCollected; groupStart = groupEnd ) {
		for ( groupEnd = groupStart + 1;
		      groupEnd < numCollected && !compare_mergable_shaders( &shaderList[groupStart], &shaderList[groupEnd] );
		      groupEnd++ )
			;
		R_MergeShaderList( &shaderList[groupStart], groupEnd - groupStart, sheetIndex++ );
	}
}

void R_SetupTextureCoordinateRemap(
		const shader_t *shader,
		float *scale,
		float *offset,
		int *outTallAxis,
		int *outWideAxis ) {
	image_t *sheet;
	image_t *image;
	int flags;
	cvar_t *picmipCvar;
	int picmipValue;
	int picmip;
	int clamped;

	sheet = shader->mergeImage;
	image = sheet->link.textureSheet;
	*outTallAxis = sheet->width < sheet->height;
	*outWideAxis = 1 - *outTallAxis;
	flags = sheet->flags;
	picmipCvar = r_picmip2;
	if ( (flags & 4) == 0 )
		picmipCvar = r_picmip;
	picmipValue = picmipCvar->integer;
	if ( (flags & 2) == 0 ) {
		picmip = 0;
	} else {
		clamped = picmipValue > 3 ? 3 : picmipValue;
		picmip = clamped & ~(clamped >> 31);
	}
	scale[0] = 1.0f / (float)image->width;
	scale[1] = 1.0f / (float)image->height;
	offset[0] = (float)sheet->state.sheet.x * scale[0];
	offset[1] = (float)sheet->state.sheet.y * scale[1];
	scale[*outTallAxis] = (float)(unsigned short)(sheet->width >> picmip) * scale[*outTallAxis];
	scale[*outWideAxis] = (float)(unsigned short)(sheet->height >> picmip) * scale[*outWideAxis];
}

int R_RemapTextureCoordinatesForSheet( const shader_t *shader, float (*texCoords)[2], int numVerts ) {
	int i;
	float s;
	float t;
	int minorAxis;
	int majorAxis;
	float scale[2];
	float offset[2];

	R_SetupTextureCoordinateRemap( shader, scale, offset, &minorAxis, &majorAxis );
	for ( i = 0; i < numVerts; ++i ) {
		s = texCoords[i][minorAxis];
		t = texCoords[i][majorAxis];
		texCoords[i][0] = s * scale[0] + offset[0];
		texCoords[i][1] = t * scale[1] + offset[1];
	}
	return i;
}


char *RE_GetShaderName( qhandle_t hShader ) {
	shader_t *result;

	result = R_GetShaderByHandle( hShader );
	if ( result == tr.defaultShader )
		return "";
	return result->name;
}

shader_t *R_GetShaderByHandle( qhandle_t hShader ) {
	if ( hShader < 0 ) {
		ri.Printf( PRINT_WARNING, "R_GetShaderByHandle: out of range hShader '%d'\n", hShader );
		return tr.defaultShader;
	}
	if ( hShader >= tr.numShaders ) {
		ri.Printf( PRINT_WARNING, "R_GetShaderByHandle: out of range hShader '%d'\n", hShader );
		return tr.defaultShader;
	}
	return tr.shaders[hShader];
}

void R_ShaderList_f( void ) {
	int count;
	int i;
	shader_t *shader;
	shaderStage_t *stage;
	int mtState;
	void ( *iterator )( int portalPass );
	const char *nameFmt;
	const char *lightStr;
	const char *mtStr;
	const char *edgeStr;
	const char *iterStr;

	ri.Printf( PRINT_ALL, "-----------------------\n" );
	count = 0;
	for ( i = 0; i < tr.numShaders; ++i ) {
		if ( ri.Cmd_Argc() > 1 )
			shader = tr.sortedShaders[i];
		else
			shader = tr.shaders[i];
		ri.Printf( PRINT_ALL, "%i ", shader->numUnfoggedPasses );
		if ( shader->lightmapIndex >= 0 )
			ri.Printf( PRINT_ALL, "L " );
		else
			ri.Printf( PRINT_ALL, "  " );
		stage = shader->stages[0];
		if ( stage ) {
			mtState = stage->bundle[1].textureEnvMode;
			if ( mtState == GL_ADD )
				ri.Printf( PRINT_ALL, "MT(a) " );
			else if ( mtState == GL_MODULATE )
				ri.Printf( PRINT_ALL, "MT(m) " );
			else if ( mtState == GL_DECAL )
				ri.Printf( PRINT_ALL, "MT(d) " );
			else
				ri.Printf( PRINT_ALL, "      " );
		} else
			ri.Printf( PRINT_ALL, "      " );
		if ( (shader->flags & SHADER_EXPLICITLY_DEFINED) != 0 )
			ri.Printf( PRINT_ALL, "E " );
		else
			ri.Printf( PRINT_ALL, "  " );
		iterator = shader->optimalStageIteratorFunc;
		if ( iterator == tr.stageIteratorFunc )
			ri.Printf( PRINT_ALL, "gen " );
		else if ( iterator == RB_StageIteratorSky )
			ri.Printf( PRINT_ALL, "sky " );
		else
			ri.Printf( PRINT_ALL, "    " );
		if ( (shader->flags & SHADER_DEFAULTED) != 0 )
			ri.Printf( PRINT_ALL, ": %s (DEFAULTED)\n", shader->name );
		else
			ri.Printf( PRINT_ALL, ": %s\n", shader->name );
		++count;
	}
	ri.Printf( PRINT_ALL, "%i total shaders\n", count );
	ri.Printf( PRINT_ALL, "------------------\n" );
}

#define MAX_SHADER_STRING_POINTERS  100000
static shaderStringPointer_t shaderStringPointerList[MAX_SHADER_STRING_POINTERS];

/*
===========================
BuildShaderChecksumLookup
===========================
*/
#define SHADER_TEXT_HASH_NODE_AT( offset ) ( (shaderStringPointer_t *)( (char *)shaderChecksumLookup + (offset) ) )
void BuildShaderChecksumLookup( void ) {
	int    braceError;
	shaderStringPointer_t *poolPtr;
	char  *tokenStart;
	char  *token;
	int    hash;
	shaderStringPointer_t *next;
	shaderStringPointer_t *entry;
	char  *data_p;

	data_p = s_shaderText;
	memset( shaderChecksumLookup, 0, sizeof( shaderChecksumLookup ) );
	if ( s_shaderText ) {
		braceError = 0;
		poolPtr = shaderStringPointerList;
		while ( 1 ) {
			tokenStart = data_p;
			if ( parseInfo->ungetReady ) {
				parseInfo->ungetReady = qfalse;
				data_p = parseInfo->backup_text;
				parseInfo->lines = parseInfo->backup_lines;
			}
			token = Com_ParseExt( &data_p, qtrue );
			if ( !*token )
				break;
			if ( !Q_stricmp( token, "{" ) ) {
				Com_UngetToken();
				if ( Com_SkipBracedSection( &data_p, 5 ) ) {
					ri.Printf( PRINT_WARNING, "Shader brace nesting depth exceeded... missing '}'?\n" );
					braceError = 1;
				}
				continue;
			}
			{
				if ( braceError ) {
					ri.Printf( PRINT_WARNING, "Look before shader '%s'\n", token );
					braceError = 0;
				}
				hash = (unsigned short)generateHashValue( token );
				hash *= sizeof( shaderStringPointer_t );
				if ( !SHADER_TEXT_HASH_NODE_AT( hash )->pStr ) {
					SHADER_TEXT_HASH_NODE_AT( hash )->pStr = tokenStart;
					continue;
				}
				{
					if ( (int)poolPtr >= (int)(shaderStringPointerList + MAX_SHADER_STRING_POINTERS) )
						ri.Error( ERR_DROP, "\x15" "MAX_SHADER_STRING_POINTERS exceeded, too many shaders" );
					next = SHADER_TEXT_HASH_NODE_AT( hash )->next;
					entry = poolPtr;
					++poolPtr;
					entry->pStr = tokenStart;
					entry->next = next;
					SHADER_TEXT_HASH_NODE_AT( hash )->next = entry;
				}
			}
		}
	}
}
#undef SHADER_TEXT_HASH_NODE_AT

void ScanAndLoadShaderFiles( void ) {
	char       **scriptsList;
	char       **fxList;
	int          numScripts;
	int          numFx;
	int          numFiles;
	int          sum;
	int          size;
	int          loadIndex;
	int          fileIndex;
	int          j;
	const char  *pathFormat;
	const char  *shaderFile;
	char        *shaderTextBuffer;
	char         shadername[MAX_QPATH];
	char        *buffers[4096];

	sum = 0;
	scriptsList = (char **)ri.FS_ListFiles( "scripts", ".shader", &numScripts );
	numFiles = numScripts;
	fxList = (char **)ri.FS_ListFiles( "fxshaders", ".shader", &numFx );
	numFiles += numFx;
	if ( !scriptsList || !numScripts ) {
		ri.Printf( PRINT_WARNING, "WARNING: no shader files found\n" );
		return;
	}

	if ( numFiles > 4096 )
		numFiles = 4096;
	for ( loadIndex = 0; loadIndex < numFiles; loadIndex++ ) {
		if ( loadIndex < numScripts )
			Com_sprintf( shadername, 64, "scripts/%s", scriptsList[loadIndex] );
		else
			Com_sprintf( shadername, 64, "fxshaders/%s", fxList[loadIndex - numScripts] );
		ri.Printf( PRINT_ALL, "...loading '%s'\n", shadername );
		size = ri.FS_ReadFile( shadername, &buffers[loadIndex] );
		sum += size;
		if ( !buffers[loadIndex] )
			ri.Error( ERR_DROP, va( "EXE_ERR_COULDNT_LOAD\x15%s", shadername ) );
	}
	shaderTextBuffer = (char *)ri.Hunk_Alloc( sum + 2 * numFiles );
	s_shaderText = shaderTextBuffer;
	for ( fileIndex = 0; fileIndex < numFiles; fileIndex++ ) {
		strcat( shaderTextBuffer, "\n" );
		strcat( shaderTextBuffer, buffers[fileIndex] );
	}
	for ( j = numFiles - 1; j >= 0; j-- ) {
		ri.FS_FreeFile( buffers[j] );
		buffers[j] = 0;
	}
	ri.FS_FreeFileList( fxList );
	ri.FS_FreeFileList( scriptsList );
	BuildShaderChecksumLookup();
}

void CreateDefaultShader( void ) {
	memset( &shader, 0, sizeof( shader ) );
	memset( stages, 0, sizeof( stages ) );
	Q_strncpyz( shader.name, "<default>", 64 );
	shader.lightmapIndex = -1;
	shader.flags = SHADER_DEFAULTED;
	shader.needsFlags = 16;
	stages[0].bundle[0].image[0] = tr.defaultImage;
	stages[0].bundle[0].texCoordComponentCount = 2;
	stages[0].bundle[0].textureEnvMode = GL_MODULATE;
	stages[0].flags = SHADER_STAGE_ACTIVE;
	stages[0].stateBits = GLS_DEPTHMASK_TRUE;
	tr.defaultShader = FinishShader();
}

void CreateShadowShader( void ) {
	memset( &shader, 0, sizeof( shader ) );
	memset( stages, 0, sizeof( stages ) );
	Q_strncpyz( shader.name, "<stencil shadow>", 64 );
	shader.lightmapIndex = -1;
	shader.sort = 20.0f;
	tr.shadowShader = FinishShader();
}

void CreateShowTrisShader( void ) {
	shader_t   *sh = &shader;
	shaderStage_t *stage  = stages;

	memset( &shader, 0, sizeof( shader ) );
	memset( stages, 0, sizeof( stages ) );
	Q_strncpyz( shader.name, "<showtris>", 64 );
	sh->lightmapIndex = -1;
	sh->flags = SHADER_NOFOG;
	sh->needsFlags = 16;
	sh->cullType = CT_TWO_SIDED;
	stages[0].bundle[0].image[0] = tr.whiteImage;
	stages[0].bundle[0].texCoordComponentCount = 2;
	stages[0].bundle[0].textureEnvMode = GL_MODULATE;
	stage->flags = SHADER_STAGE_ACTIVE;
	stage->stateBits = GLS_DEPTHMASK_TRUE | GLS_POLYMODE_LINE;
	stage->rgbGen = CGEN_SURFACE_COUNT;
	stage->alphaGen = AGEN_IDENTITY;
	if ( r_optimize->integer ) {
		stage->constantColor[0] = tr.identityLightByte;
		stage->constantColor[1] = tr.identityLightByte;
		stage->constantColor[2] = 0;
	} else {
		stage->constantColor[0] = tr.identityLightByte;
		stage->constantColor[1] = tr.identityLightByte;
		stage->constantColor[2] = tr.identityLightByte;
	}
	tr.showTrisShader = FinishShader();
}

void CreateShowImagesShader( void ) {
	shader_t   *sh = &shader;
	shaderStage_t *stage  = stages;

	memset( &shader, 0, sizeof( shader ) );
	memset( stages, 0, sizeof( stages ) );
	Q_strncpyz( shader.name, "<showimages>", 64 );
	sh->lightmapIndex = -1;
	sh->flags = SHADER_NOFOG;
	sh->needsFlags = 16;
	sh->cullType = CT_TWO_SIDED;
	stages[0].bundle[0].image[0] = tr.whiteImage;
	stages[0].bundle[0].texCoordComponentCount = 2;
	stages[0].bundle[0].textureEnvMode = GL_MODULATE;
	stage->flags = SHADER_STAGE_ACTIVE;
	stage->stateBits = GLS_DEPTHTEST_DISABLE;
	stage->rgbGen = CGEN_IDENTITY_LIGHTING;
	stage->alphaGen = AGEN_IDENTITY;
	stage->constantColor[0] = tr.identityLightByte;
	stage->constantColor[1] = tr.identityLightByte;
	stage->constantColor[2] = tr.identityLightByte;
	tr.showImagesShader = FinishShader();
}

void CreateScreenShader( void ) {
	memset( &shader, 0, sizeof( shader ) );
	memset( stages, 0, sizeof( stages ) );
	Q_strncpyz( shader.name, "<screen>", 64 );
	shader.lightmapIndex = -4;
	shader.flags = SHADER_NOFOG;
	shader.needsFlags = 80;
	shader.cullType = CT_TWO_SIDED;
	stages[0].bundle[0].image[0] = tr.screenImage;
	stages[0].bundle[0].texCoordComponentCount = 2;
	stages[0].bundle[0].textureEnvMode = GL_MODULATE;
	stages[0].flags = SHADER_STAGE_ACTIVE;
	stages[0].stateBits = GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA;
	stages[0].rgbGen = CGEN_EXACT_VERTEX;
	stages[0].alphaGen = AGEN_VERTEX;
	tr.screenImageShader = FinishShader();
}

void CreateInternalShaders( void ) {
	tr.numShaders = 0;
	CreateDefaultShader();
	CreateShadowShader();
	CreateShowTrisShader();
	CreateShowImagesShader();
	CreateScreenShader();
}

void CreateExternalShaders( void ) {
	tr.flareShader = R_FindShader( "flareShader", -1, 1, 4 );
	tr.spotLightShader = R_FindShader( "spotLight", -1, 1, 4 );
	tr.dlightShader = R_FindShader( "dlightshader", -1, 1, 4 );
}

void R_InitShaders( void ) {
	glfogNum = 0;
	ri.Printf( PRINT_ALL, "Initializing Shaders\n" );
	memset( hashTable, 0, sizeof( hashTable ) );
	tr.numShaders = 0;
	CreateDefaultShader();
	CreateShadowShader();
	CreateShowTrisShader();
	CreateShowImagesShader();
	CreateScreenShader();
	ScanAndLoadShaderFiles();
	tr.flareShader = R_FindShader( "flareShader", -1, 1, 4 );
	tr.spotLightShader = R_FindShader( "spotLight", -1, 1, 4 );
	tr.dlightShader = R_FindShader( "dlightshader", -1, 1, 4 );
}
