#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "../qcommon/qcommon.h"
#include "../qcommon/win_vars.h"

/* GLW_InitExtensions fills the driver slots alongside the qgl pointers. */
#define QGL_DRIVER_SLOTS
#include "../renderer/qgl.h"
#include "win_wgl.h"
#include "../renderer/tr_public.h"
#include "../renderer/tr_local.h"


/*
=================
GLimp_LogComment

writes comment to the QGL log file.
=================
*/
void GLimp_LogComment( char *comment ) {
	if ( glw_state.log_fp )
		fprintf( glw_state.log_fp, "%s", comment );
}


#define RCVAR( n )  ( (cvar_t *)( n ) )

/* The errors of missing driver features: the tail appends the localized
 * EXE_ERR_GET_NEWEST_DRIVERS.  It is split because 'E' is a hex digit. */
#define GLW_DRIVER_ERR_FMT  "%s\x15\n\n\x14" "EXE_ERR_GET_NEWEST_DRIVERS"

#define QGL_GetString( e )      qglGetString( e )
#define QGL_GetIntegerv( e, p ) qglGetIntegerv( ( e ), ( p ) )

#define GLW_EXTENSIONS          ( (const char *)glConfig.extensions_string )

/* GLW_SetMode return codes. */
typedef enum {
	RSERR_OK,

	RSERR_INVALID_FULLSCREEN,
	RSERR_INVALID_MODE,

	RSERR_UNKNOWN
} rserr_t;

#define WINDOW_CLASS_NAME   GAME_WINDOW_NAME


int      glw_allowSoftwareGL;       /* r_allowSoftwareGL cvar_t* */
glwstate_t glw_state;

static PIXELFORMATDESCRIPTOR    glw_pfd;
static int                      s_classRegistered;

/* qglX = dllX = qwglGetProcAddress( name ) */
#define GLW_BIND( n, name ) \
	( *(PROC *)&dll##n = qwglGetProcAddress( name ), qgl##n = dll##n )
#define GLW_BIND_WGL( n, name ) \
	( *(PROC *)&dllwgl##n = qwglGetProcAddress( name ), qwgl##n = dllwgl##n )
#define GLW_BIND_QGL_FIRST( n, name ) \
	( *(PROC *)&qgl##n = qwglGetProcAddress( name ), dll##n = qgl##n )

static qboolean GLW_HaveGLVersion( int major, int minor ) {
	char	version[1024];
	int		haveMajor, haveMinor;
	char	*dot;

	strncpy( version, (const char *)glConfig.version_string, sizeof( version ) );
	version[sizeof( version ) - 1] = '\0';

	haveMajor = atoi( version );
	dot = strchr( version, '.' );
	haveMinor = dot ? atoi( dot + 1 ) : 0;

	if ( haveMajor < major || ( haveMajor == major && haveMinor < minor ) ) {
		return qfalse;
	}
	return qtrue;
}

static qboolean GLW_HaveExtension( const char *ext, const char *extensions ) {
	size_t	len;
	char	*p;

	len = strlen( ext );
	p = strstr( (char *)extensions, ext );
	while ( p ) {
		if ( ( p == extensions || isspace( *( p - 1 ) ) ) &&
			 ( isspace( p[len] ) || p[len] == '\0' ) ) {
			return qtrue;
		}
		p = strstr( p + 1, ext );
	}
	return qfalse;
}

void GLW_DriverError( const char *reason ) {
	ri.Error( ERR_FATAL, va( GLW_DRIVER_ERR_FMT, reason ) );
}

static void GLW_MissingFeature( void ) {
	ri.Printf( PRINT_ALL, "\nGL_VENDOR: %s\n", glConfig.vendor_string );
	ri.Printf( PRINT_ALL, "GL_RENDERER: %s\n", glConfig.renderer_string );
	ri.Printf( PRINT_ALL, "GL_VERSION: %s\n", glConfig.version_string );
	ri.Printf( PRINT_ALL, "GL_EXTENSIONS: %s\n", glConfig.extensions_string );
	ri.Error( ERR_FATAL, va( GLW_DRIVER_ERR_FMT, "EXE_ERR_VIDEOCARD_MISSING_FEATURE" ) );
}

static void GLW_InitVertexProgramExtension( void ) {
	GLW_BIND( VertexAttrib1sARB,   "glVertexAttrib1sARB" );
	GLW_BIND( VertexAttrib1fARB,   "glVertexAttrib1fARB" );
	GLW_BIND( VertexAttrib1dARB,   "glVertexAttrib1dARB" );
	GLW_BIND( VertexAttrib2sARB,   "glVertexAttrib2sARB" );
	GLW_BIND( VertexAttrib2fARB,   "glVertexAttrib2fARB" );
	GLW_BIND( VertexAttrib2dARB,   "glVertexAttrib2dARB" );
	GLW_BIND( VertexAttrib3sARB,   "glVertexAttrib3sARB" );
	GLW_BIND( VertexAttrib3fARB,   "glVertexAttrib3fARB" );
	GLW_BIND( VertexAttrib3dARB,   "glVertexAttrib3dARB" );
	GLW_BIND( VertexAttrib4sARB,   "glVertexAttrib4sARB" );
	GLW_BIND( VertexAttrib4fARB,   "glVertexAttrib4fARB" );
	GLW_BIND( VertexAttrib4dARB,   "glVertexAttrib4dARB" );
	GLW_BIND( VertexAttrib4NubARB, "glVertexAttrib4NubARB" );
	GLW_BIND( VertexAttrib1svARB,  "glVertexAttrib1svARB" );
	GLW_BIND( VertexAttrib1fvARB,  "glVertexAttrib1fvARB" );
	GLW_BIND( VertexAttrib1dvARB,  "glVertexAttrib1dvARB" );
	GLW_BIND( VertexAttrib2svARB,  "glVertexAttrib2svARB" );
	GLW_BIND( VertexAttrib2fvARB,  "glVertexAttrib2fvARB" );
	GLW_BIND( VertexAttrib2dvARB,  "glVertexAttrib2dvARB" );
	GLW_BIND( VertexAttrib3svARB,  "glVertexAttrib3svARB" );
	GLW_BIND( VertexAttrib3fvARB,  "glVertexAttrib3fvARB" );
	GLW_BIND( VertexAttrib3dvARB,  "glVertexAttrib3dvARB" );
	GLW_BIND( VertexAttrib4bvARB,  "glVertexAttrib4bvARB" );
	GLW_BIND( VertexAttrib4svARB,  "glVertexAttrib4svARB" );
	GLW_BIND( VertexAttrib4ivARB,  "glVertexAttrib4ivARB" );
	GLW_BIND( VertexAttrib4ubvARB, "glVertexAttrib4ubvARB" );
	GLW_BIND( VertexAttrib4usvARB, "glVertexAttrib4usvARB" );
	GLW_BIND( VertexAttrib4uivARB, "glVertexAttrib4uivARB" );
	GLW_BIND( VertexAttrib4fvARB,  "glVertexAttrib4fvARB" );
	GLW_BIND( VertexAttrib4dvARB,  "glVertexAttrib4dvARB" );
	GLW_BIND( VertexAttrib4NbvARB,  "glVertexAttrib4NbvARB" );
	GLW_BIND( VertexAttrib4NsvARB,  "glVertexAttrib4NsvARB" );
	GLW_BIND( VertexAttrib4NivARB,  "glVertexAttrib4NivARB" );
	GLW_BIND( VertexAttrib4NubvARB, "glVertexAttrib4NubvARB" );
	GLW_BIND( VertexAttrib4NusvARB, "glVertexAttrib4NusvARB" );
	GLW_BIND( VertexAttrib4NuivARB, "glVertexAttrib4NuivARB" );
	GLW_BIND( VertexAttribPointerARB, "glVertexAttribPointerARB" );
	GLW_BIND( EnableVertexAttribArrayARB,  "glEnableVertexAttribArrayARB" );
	GLW_BIND( DisableVertexAttribArrayARB, "glDisableVertexAttribArrayARB" );
	GLW_BIND( ProgramStringARB,    "glProgramStringARB" );
	GLW_BIND( BindProgramARB,      "glBindProgramARB" );
	GLW_BIND( DeleteProgramsARB,   "glDeleteProgramsARB" );
	GLW_BIND( GenProgramsARB,      "glGenProgramsARB" );
	GLW_BIND( ProgramEnvParameter4fARB,   "glProgramEnvParameter4fARB" );
	GLW_BIND( ProgramEnvParameter4dARB,   "glProgramEnvParameter4dARB" );
	GLW_BIND( ProgramEnvParameter4fvARB,  "glProgramEnvParameter4fvARB" );
	GLW_BIND( ProgramEnvParameter4dvARB,  "glProgramEnvParameter4dvARB" );
	GLW_BIND( ProgramLocalParameter4fARB,  "glProgramLocalParameter4fARB" );
	GLW_BIND( ProgramLocalParameter4dARB,  "glProgramLocalParameter4dARB" );
	GLW_BIND( ProgramLocalParameter4fvARB, "glProgramLocalParameter4fvARB" );
	GLW_BIND( ProgramLocalParameter4dvARB, "glProgramLocalParameter4dvARB" );
	GLW_BIND( GetProgramEnvParameterfvARB, "glGetProgramEnvParameterfvARB" );
	GLW_BIND( GetProgramEnvParameterdvARB, "glGetProgramEnvParameterdvARB" );
	GLW_BIND( GetProgramLocalParameterfvARB, "glGetProgramLocalParameterfvARB" );
	GLW_BIND( GetProgramLocalParameterdvARB, "glGetProgramLocalParameterdvARB" );
	GLW_BIND( GetProgramivARB,     "glGetProgramivARB" );
	GLW_BIND( GetProgramStringARB, "glGetProgramStringARB" );
	GLW_BIND( GetVertexAttribdvARB, "glGetVertexAttribdvARB" );
	GLW_BIND( GetVertexAttribfvARB, "glGetVertexAttribfvARB" );
	GLW_BIND( GetVertexAttribivARB, "glGetVertexAttribivARB" );
	GLW_BIND( GetVertexAttribPointervARB, "glGetVertexAttribPointervARB" );
	GLW_BIND( IsProgramARB,        "glIsProgramARB" );
}

static void GLW_InitExtensions( void ) {
	int			combiners;

	qglActiveTextureARB          = NULL;
	qglClientActiveTextureARB    = NULL;
	qglLockArraysEXT             = NULL;
	qglUnlockArraysEXT           = NULL;
	qglPNTrianglesiATI           = NULL;
	qglPNTrianglesfATI           = NULL;
	qglNewObjectBufferATI        = NULL;
	qglIsObjectBufferATI         = NULL;
	qglUpdateObjectBufferATI     = NULL;
	qglGetObjectBufferfvATI      = NULL;
	qglGetObjectBufferivATI      = NULL;
	qglFreeObjectBufferATI       = NULL;
	qglArrayObjectATI            = NULL;
	qglGetArrayObjectfvATI       = NULL;
	qglGetArrayObjectivATI       = NULL;
	qglVariantArrayObjectATI     = NULL;
	qglGetVariantArrayObjectfvATI = NULL;
	qglGetVariantArrayObjectivATI = NULL;
	glConfig.anisotropicAvailable = 0;
	glConfig.NVFogAvailable      = 0;
	glConfig.NVFogMode           = 0;

	ri.Printf( PRINT_ALL, "Initializing OpenGL extensions\n" );

	if ( GLW_HaveGLVersion( 1, 3 ) ) {
		GLW_BIND( CompressedTexImage3DARB,    "glCompressedTexImage3D" );
		GLW_BIND( CompressedTexImage2DARB,    "glCompressedTexImage2D" );
		GLW_BIND( CompressedTexImage1DARB,    "glCompressedTexImage1D" );
		GLW_BIND( CompressedTexSubImage3DARB, "glCompressedTexSubImage3D" );
		GLW_BIND( CompressedTexSubImage2DARB, "glCompressedTexSubImage2D" );
		GLW_BIND_QGL_FIRST( CompressedTexSubImage1D, "glCompressedTexSubImage1D" );
		GLW_BIND( GetCompressedTexImage,      "glGetCompressedTexImage" );
	} else {
		if ( !GLW_HaveExtension( "GL_ARB_texture_compression", GLW_EXTENSIONS ) ) {
			GLW_MissingFeature();
		}
		GLW_BIND( CompressedTexImage3DARB,    "glCompressedTexImage3DARB" );
		GLW_BIND( CompressedTexImage2DARB,    "glCompressedTexImage2DARB" );
		GLW_BIND( CompressedTexImage1DARB,    "glCompressedTexImage1DARB" );
		GLW_BIND( CompressedTexSubImage3DARB, "glCompressedTexSubImage3DARB" );
		GLW_BIND( CompressedTexSubImage2DARB, "glCompressedTexSubImage2DARB" );
		GLW_BIND_QGL_FIRST( CompressedTexSubImage1D, "glCompressedTexSubImage1DARB" );
		GLW_BIND( GetCompressedTexImage,      "glGetCompressedTexImageARB" );
	}
	if ( !GLW_HaveExtension( "GL_EXT_texture_compression_s3tc", GLW_EXTENSIONS ) ) {
		GLW_MissingFeature();
	}

	qglDrawRangeElementsEXT = NULL;
	if ( GLW_HaveGLVersion( 1, 2 ) ) {
		if ( r_ext_draw_range_elements->integer ) {
			GLW_BIND( DrawRangeElementsEXT, "glDrawRangeElements" );
			ri.Printf( PRINT_ALL, "...using OpenGL 1.2 draw element range\n" );
		} else {
			ri.Printf( PRINT_ALL, "...ignoring OpenGL 1.2 draw element range\n" );
		}
	} else if ( GLW_HaveExtension( "GL_EXT_draw_range_elements", GLW_EXTENSIONS ) ) {
		if ( r_ext_draw_range_elements->integer ) {
			GLW_BIND( DrawRangeElementsEXT, "glDrawRangeElementsEXT" );
			ri.Printf( PRINT_ALL, "...using GL_EXT_draw_range_elements\n" );
		} else {
			ri.Printf( PRINT_ALL, "...ignoring GL_EXT_draw_range_elements\n" );
		}
	} else {
		ri.Printf( PRINT_ALL, "...GL_EXT_draw_range_elements not found\n" );
	}

	glConfig.textureEnvAddAvailable = 0;
	if ( GLW_HaveGLVersion( 1, 3 ) ) {
		if ( r_arb_texture_env_add->integer ) {
			glConfig.textureEnvAddAvailable = 1;
			ri.Printf( PRINT_ALL, "...using OpenGL 1.3 texture add environment mode\n" );
		} else {
			ri.Printf( PRINT_ALL, "...ignoring OpenGL 1.3 texture add environment mode\n" );
		}
	} else if ( GLW_HaveExtension( "GL_EXT_texture_env_add", GLW_EXTENSIONS ) ) {
		if ( r_arb_texture_env_add->integer ) {
			glConfig.textureEnvAddAvailable = 1;
			ri.Printf( PRINT_ALL, "...using GL_EXT_texture_env_add\n" );
		} else {
			ri.Printf( PRINT_ALL, "...ignoring GL_EXT_texture_env_add\n" );
		}
	} else {
		ri.Printf( PRINT_ALL, "...GL_EXT_texture_env_add not found\n" );
	}

	glConfig.textureEnvCombine = 0;
	if ( GLW_HaveGLVersion( 1, 3 ) ) {
		if ( r_arb_texture_env_combine->integer ) {
			glConfig.textureEnvCombine = 1;
			ri.Printf( PRINT_ALL, "...using OpenGL 1.3 texture combine environment mode\n" );
		} else {
			ri.Printf( PRINT_ALL, "...ignoring OpenGL 1.3 texture combine environment mode\n" );
		}
	} else if ( GLW_HaveExtension( "GL_ARB_texture_env_combine", GLW_EXTENSIONS ) ) {
		if ( r_arb_texture_env_combine->integer ) {
			glConfig.textureEnvCombine = 1;
			ri.Printf( PRINT_ALL, "...using GL_ARB_texture_env_combine\n" );
		} else {
			ri.Printf( PRINT_ALL, "...ignoring GL_ARB_texture_env_combine\n" );
		}
	} else {
		ri.Printf( PRINT_ALL, "...GL_ARB_texture_env_combine not found\n" );
	}

	glConfig.textureEnvDot3 = 0;
	if ( GLW_HaveGLVersion( 1, 3 ) ) {
		if ( r_arb_texture_env_dot3->integer ) {
			glConfig.textureEnvDot3 = 1;
			ri.Printf( PRINT_ALL, "...using OpenGL 1.3 texture dot3 environment mode\n" );
		} else {
			ri.Printf( PRINT_ALL, "...ignoring OpenGL 1.3 texture dot3 environment mode\n" );
		}
	} else if ( GLW_HaveExtension( "GL_ARB_texture_env_dot3", GLW_EXTENSIONS ) ) {
		if ( r_arb_texture_env_dot3->integer && glConfig.textureEnvCombine ) {
			glConfig.textureEnvDot3 = 1;
			ri.Printf( PRINT_ALL, "...using GL_ARB_texture_env_dot3\n" );
		} else {
			ri.Printf( PRINT_ALL, "...ignoring GL_ARB_texture_env_dot3\n" );
		}
	} else {
		ri.Printf( PRINT_ALL, "...GL_ARB_texture_env_dot3 not found\n" );
	}

	glConfig.textureCubeMap = 0;
	if ( GLW_HaveGLVersion( 1, 3 ) ) {
		if ( r_arb_texture_cube_map->integer ) {
			glConfig.textureCubeMap = 1;
			ri.Printf( PRINT_ALL, "...using OpenGL 1.3 cube map textures\n" );
		} else {
			ri.Printf( PRINT_ALL, "...ignoring OpenGL 1.3 cube map textures\n" );
		}
	} else if ( GLW_HaveExtension( "GL_ARB_texture_cube_map", GLW_EXTENSIONS ) ) {
		if ( r_arb_texture_cube_map->integer ) {
			glConfig.textureCubeMap = 1;
			ri.Printf( PRINT_ALL, "...using GL_ARB_texture_cube_map\n" );
		} else {
			ri.Printf( PRINT_ALL, "...ignoring GL_ARB_texture_cube_map\n" );
		}
	} else {
		ri.Printf( PRINT_ALL, "...GL_ARB_texture_cube_map not found\n" );
	}

	glConfig.ARBVertexProgram = 0;
	if ( GLW_HaveExtension( "GL_ARB_vertex_program", GLW_EXTENSIONS ) ) {
		if ( r_arb_vertex_program->integer ) {
			glConfig.ARBVertexProgram = 1;
			GLW_InitVertexProgramExtension();
			ri.Printf( PRINT_ALL, "...using GL_ARB_vertex_program\n" );
		} else {
			ri.Printf( PRINT_ALL, "...ignoring GL_ARB_vertex_program\n" );
		}
	} else {
		ri.Printf( PRINT_ALL, "...GL_ARB_vertex_program not found\n" );
	}

	glConfig.NVTextureShader = 0;
	if ( GLW_HaveExtension( "GL_NV_texture_shader", GLW_EXTENSIONS ) ) {
		if ( r_nv_texture_shader->integer ) {
			glConfig.NVTextureShader = 1;
			ri.Printf( PRINT_ALL, "...using GL_NV_texture_shader\n" );
		} else {
			ri.Printf( PRINT_ALL, "...ignoring GL_NV_texture_shader\n" );
		}
	} else {
		ri.Printf( PRINT_ALL, "...GL_NV_texture_shader not found\n" );
	}

	glConfig.NVRegisterCombiners = 0;
	if ( GLW_HaveExtension( "GL_NV_register_combiners", GLW_EXTENSIONS ) ) {
		if ( r_nv_register_combiners->integer ) {
			glConfig.NVRegisterCombiners = 1;
			ri.Printf( PRINT_ALL, "...using GL_NV_register_combiners\n" );
			GLW_BIND( CombinerParameterfvNV, "glCombinerParameterfvNV" );
			GLW_BIND( CombinerParameterfNV,  "glCombinerParameterfNV" );
			GLW_BIND( CombinerParameterivNV, "glCombinerParameterivNV" );
			GLW_BIND( CombinerParameteriNV,  "glCombinerParameteriNV" );
			GLW_BIND( CombinerInputNV,       "glCombinerInputNV" );
			GLW_BIND( CombinerOutputNV,      "glCombinerOutputNV" );
			GLW_BIND( FinalCombinerInputNV,  "glFinalCombinerInputNV" );
			GLW_BIND( GetCombinerInputParameterfvNV,  "glGetCombinerInputParameterfvNV" );
			GLW_BIND( GetCombinerInputParameterivNV,  "glGetCombinerInputParameterivNV" );
			GLW_BIND( GetCombinerOutputParameterfvNV, "glGetCombinerOutputParameterfvNV" );
			GLW_BIND( GetCombinerOutputParameterivNV, "glGetCombinerOutputParameterivNV" );
			GLW_BIND( GetFinalCombinerInputParameterfvNV, "glGetFinalCombinerInputParameterfvNV" );
			GLW_BIND( GetFinalCombinerInputParameterivNV, "glGetFinalCombinerInputParameterivNV" );

			if ( GLW_HaveExtension( "GL_NV_register_combiners2", GLW_EXTENSIONS ) ) {
				qglGetIntegerv( GL_MAX_GENERAL_COMBINERS_NV, &combiners );
				if ( combiners < 8 ) {
					ri.Printf( PRINT_ALL,
						"...ignoring GL_NV_register_combiners2 because "
						"GL_MAX_GENERAL_COMBINERS_NV is %i < 8\n", combiners );
				} else if ( r_nv_register_combiners->integer >= 2 ) {
					glConfig.NVRegisterCombiners = 2;
					ri.Printf( PRINT_ALL, "...using GL_NV_register_combiners2\n" );
					GLW_BIND( CombinerStageParameterfvNV, "glCombinerStageParameterfvNV" );
					GLW_BIND( GetCombinerStageParameterfvNV, "glGetCombinerStageParameterfvNV" );
				} else {
					ri.Printf( PRINT_ALL, "...ignoring GL_NV_register_combiners2\n" );
				}
			} else {
				ri.Printf( PRINT_ALL, "...GL_NV_register_combiners2 not found\n" );
			}
		} else {
			ri.Printf( PRINT_ALL, "...ignoring GL_NV_register_combiners\n" );
		}
	} else {
		ri.Printf( PRINT_ALL, "...GL_NV_register_combiners not found\n" );
	}

	GLW_BIND_WGL( SwapIntervalEXT, "wglSwapIntervalEXT" );
	if ( qwglSwapIntervalEXT ) {
		ri.Printf( PRINT_ALL, "...using WGL_EXT_swap_control\n" );
		r_swapInterval->modified = qtrue;
	} else {
		ri.Printf( PRINT_ALL, "...WGL_EXT_swap_control not found\n" );
	}

	if ( GLW_HaveGLVersion( 1, 3 ) ) {
		GLW_BIND( ActiveTextureARB,       "glActiveTexture" );
		GLW_BIND( ClientActiveTextureARB, "glClientActiveTexture" );
		if ( !qglActiveTextureARB || !qglClientActiveTextureARB ) {
			ri.Error( ERR_FATAL, va( GLW_DRIVER_ERR_FMT, "EXE_ERR_MULTITEX_INIT_FAIL" ) );
		}
		qglGetIntegerv( GL_MAX_TEXTURE_UNITS_ARB, &glConfig.maxActiveTextures );
		if ( glConfig.maxActiveTextures <= 1 ) {
			ri.Error( ERR_FATAL, va( GLW_DRIVER_ERR_FMT, "EXE_ERR_MULTITEX_BAD_MAX" ) );
		}
		if ( glConfig.maxActiveTextures > 8 ) {
			glConfig.maxActiveTextures = 8;
		}
		if ( r_maxActiveTextures->integer >= 2 &&
			 glConfig.maxActiveTextures > r_maxActiveTextures->integer ) {
			glConfig.maxActiveTextures = r_maxActiveTextures->integer;
		}
		ri.Printf( PRINT_ALL, "...using OpenGL 1.3 multitexture\n",
				   glConfig.maxActiveTextures );
	} else if ( GLW_HaveExtension( "GL_ARB_multitexture", GLW_EXTENSIONS ) ) {
		GLW_BIND( ActiveTextureARB,       "glActiveTextureARB" );
		GLW_BIND( ClientActiveTextureARB, "glClientActiveTextureARB" );
		if ( !qglActiveTextureARB || !qglClientActiveTextureARB ) {
			ri.Error( ERR_FATAL, va( GLW_DRIVER_ERR_FMT, "EXE_ERR_ARB_MULTITEX_INIT_FAILED" ) );
		}
		qglGetIntegerv( GL_MAX_TEXTURE_UNITS_ARB, &glConfig.maxActiveTextures );
		if ( glConfig.maxActiveTextures <= 1 ) {
			ri.Error( ERR_FATAL, va( GLW_DRIVER_ERR_FMT, "EXE_ERR_ARB_MULTITEX_BAD_MAX" ) );
		}
		if ( glConfig.maxActiveTextures > 8 ) {
			glConfig.maxActiveTextures = 8;
		}
		if ( r_maxActiveTextures->integer >= 2 &&
			 glConfig.maxActiveTextures > r_maxActiveTextures->integer ) {
			glConfig.maxActiveTextures = r_maxActiveTextures->integer;
		}
		ri.Printf( PRINT_ALL,
			"...using GL_ARB_multitexture with %i max textures\n", glConfig.maxActiveTextures );
	} else {
		GLW_MissingFeature();
	}

	if ( GLW_HaveExtension( "GL_EXT_compiled_vertex_array", GLW_EXTENSIONS ) ) {
		if ( r_ext_compiled_vertex_array->integer ) {
			ri.Printf( PRINT_ALL, "...using GL_EXT_compiled_vertex_array\n" );
			GLW_BIND( LockArraysEXT,   "glLockArraysEXT" );
			GLW_BIND( UnlockArraysEXT, "glUnlockArraysEXT" );
		} else {
			ri.Printf( PRINT_ALL, "...ignoring GL_EXT_compiled_vertex_array\n" );
		}
	} else {
		ri.Printf( PRINT_ALL, "...GL_EXT_compiled_vertex_array not found\n" );
	}

	glConfig.rescaleNormal = 0;
	if ( GLW_HaveGLVersion( 1, 2 ) ) {
		if ( r_ext_rescale_normal->integer ) {
			glConfig.rescaleNormal = 1;
			ri.Printf( PRINT_ALL, "...using OpenGL 1.2 normal rescaling\n" );
		} else {
			ri.Printf( PRINT_ALL, "...ignoring OpenGL 1.2 normal rescaling\n" );
		}
	} else if ( GLW_HaveExtension( "GL_EXT_rescale_normal", GLW_EXTENSIONS ) ) {
		if ( r_ext_rescale_normal->integer ) {
			ri.Printf( PRINT_ALL, "...using GL_EXT_rescale_normal\n" );
			glConfig.rescaleNormal = 1;
		} else {
			ri.Printf( PRINT_ALL, "...ignoring GL_EXT_rescale_normal\n" );
		}
	} else {
		ri.Printf( PRINT_ALL, "...GL_EXT_rescale_normal not found\n" );
	}

	if ( GLW_HaveExtension( "GL_ATI_pn_triangles", GLW_EXTENSIONS ) ) {
		if ( r_ati_pntriangles->integer ) {
			ri.Printf( PRINT_ALL, "...using GL_ATI_pn_triangles\n" );
			GLW_BIND( PNTrianglesiATI, "glPNTrianglesiATI" );
			GLW_BIND( PNTrianglesfATI, "glPNTrianglesfATI" );
		} else {
			ri.Printf( PRINT_ALL, "...ignoring GL_ATI_pn_triangles\n" );
		}
	} else {
		ri.Printf( PRINT_ALL, "...GL_ATI_pn_triangles not found\n" );
		ri.Cvar_Set( "r_ati_pntriangles", "0" );
	}

	if ( GLW_HaveExtension( "GL_ARB_vertex_buffer_object", GLW_EXTENSIONS ) ) {
		if ( r_arb_vertex_buffer_object->integer ) {
			GLW_BIND( BindBufferARB,     "glBindBufferARB" );
			GLW_BIND( DeleteBuffersARB,  "glDeleteBuffersARB" );
			GLW_BIND( GenBuffersARB,     "glGenBuffersARB" );
			GLW_BIND( IsBufferARB,       "glIsBufferARB" );
			GLW_BIND( BufferDataARB,     "glBufferDataARB" );
			GLW_BIND( BufferSubDataARB,  "glBufferSubDataARB" );
			GLW_BIND( GetBufferSubDataARB, "glGetBufferSubDataARB" );
			GLW_BIND( MapBufferARB,      "glMapBufferARB" );
			GLW_BIND( UnmapBufferARB,    "glUnmapBufferARB" );
			GLW_BIND( GetBufferParameterivARB, "glGetBufferParameterivARB" );
			GLW_BIND( GetBufferPointervARB,    "glGetBufferPointervARB" );
			glConfig.ARBVertexBufferObject = 1;
			ri.Printf( PRINT_ALL, "...using GL_ARB_vertex_buffer_object\n" );
		} else {
			ri.Printf( PRINT_ALL, "...ignoring GL_ARB_vertex_buffer_object\n" );
		}
	} else {
		ri.Printf( PRINT_ALL, "...GL_ARB_vertex_buffer_object not found\n" );
	}

	if ( GLW_HaveExtension( "GL_NV_fog_distance", GLW_EXTENSIONS ) ) {
		if ( r_nv_fog_dist->integer ) {
			glConfig.NVFogAvailable = 1;
			ri.Printf( PRINT_ALL, "...using GL_NV_fog_distance\n" );
		} else {
			ri.Printf( PRINT_ALL, "...ignoring GL_NV_fog_distance\n" );
			qglFogi( GL_FOG_DISTANCE_MODE_NV, GL_EYE_PLANE_ABSOLUTE_NV );
		}
		ri.Cvar_Set( "r_nv_fog_available", "1" );
	} else {
		ri.Printf( PRINT_ALL, "...GL_NV_fog_distance not found\n" );
		ri.Cvar_Set( "r_nv_fog_dist", "0" );
		ri.Cvar_Set( "r_nv_fog_available", "0" );
	}

	if ( GLW_HaveExtension( "GL_NV_vertex_array_range", GLW_EXTENSIONS ) ||
		 GLW_HaveExtension( "GL_NV_vertex_array_range2", GLW_EXTENSIONS ) ) {
		if ( r_nv_vertex_array_range->integer && !glConfig.ARBVertexBufferObject ) {
			GLW_BIND( FlushVertexArrayRangeNV, "glFlushVertexArrayRangeNV" );
			GLW_BIND( VertexArrayRangeNV,      "glVertexArrayRangeNV" );
			GLW_BIND_WGL( AllocateMemoryNV,       "wglAllocateMemoryNV" );
			GLW_BIND_WGL( FreeMemoryNV,           "wglFreeMemoryNV" );
			glConfig.NVVertexArrayRange = 1;
			ri.Printf( PRINT_ALL, "...using GL_NV_vertex_array_range\n" );

			if ( GLW_HaveExtension( "GL_NV_vertex_array_range2", GLW_EXTENSIONS ) ) {
				if ( r_nv_vertex_array_range->integer == 2 ) {
					glConfig.NVVertexArrayRange = 2;
					ri.Printf( PRINT_ALL, "...using GL_NV_vertex_array_range2\n" );
				} else {
					ri.Printf( PRINT_ALL, "...ignoring GL_NV_vertex_array_range2\n" );
				}
			} else {
				ri.Printf( PRINT_ALL, "...GL_NV_vertex_array_range2 not found\n" );
			}
		} else {
			ri.Printf( PRINT_ALL, "...ignoring GL_NV_vertex_array_range" );
		}
	} else {
		ri.Printf( PRINT_ALL, "...GL_NV_vertex_array_range not found\n" );
	}

	if ( GLW_HaveExtension( "GL_NV_fence", GLW_EXTENSIONS ) ) {
		if ( r_nv_fence->integer && !glConfig.ARBVertexBufferObject ) {
			GLW_BIND( DeleteFencesNV, "glDeleteFencesNV" );
			GLW_BIND( GenFencesNV,    "glGenFencesNV" );
			GLW_BIND( IsFenceNV,      "glIsFenceNV" );
			GLW_BIND( TestFenceNV,    "glTestFenceNV" );
			GLW_BIND( GetFenceivNV,   "glGetFenceivNV" );
			GLW_BIND( FinishFenceNV,  "glFinishFenceNV" );
			GLW_BIND( SetFenceNV,     "glSetFenceNV" );
			glConfig.NVFenceAvailable = 1;
			ri.Printf( PRINT_ALL, "...using GL_NV_fence\n" );
		} else {
			ri.Printf( PRINT_ALL, "...ignoring GL_NV_fence\n" );
		}
	} else {
		ri.Printf( PRINT_ALL, "...GL_NV_fence not found\n" );
	}

	if ( GLW_HaveExtension( "GL_ATI_vertex_array_object", GLW_EXTENSIONS ) ) {
		if ( r_ati_vertex_array_object->integer &&
			 !glConfig.ARBVertexBufferObject && !glConfig.NVVertexArrayRange ) {
			GLW_BIND( NewObjectBufferATI,    "glNewObjectBufferATI" );
			GLW_BIND( IsObjectBufferATI,     "glIsObjectBufferATI" );
			GLW_BIND( UpdateObjectBufferATI, "glUpdateObjectBufferATI" );
			GLW_BIND( GetObjectBufferfvATI,  "glGetObjectBufferfvATI" );
			GLW_BIND( GetObjectBufferivATI,  "glGetObjectBufferivATI" );
			GLW_BIND( FreeObjectBufferATI,   "glFreeObjectBufferATI" );
			GLW_BIND( ArrayObjectATI,        "glArrayObjectATI" );
			GLW_BIND( GetArrayObjectfvATI,   "glGetArrayObjectfvATI" );
			GLW_BIND( GetArrayObjectivATI,   "glGetArrayObjectivATI" );
			GLW_BIND( VariantArrayObjectATI, "glVariantArrayObjectATI" );
			GLW_BIND( GetVariantArrayObjectfvATI, "glGetVariantArrayObjectfvATI" );
			GLW_BIND( GetVariantArrayObjectivATI, "glGetVariantArrayObjectivATI" );
			glConfig.ATIVertexArrayObject = 1;
			ri.Printf( PRINT_ALL, "...using GL_ATI_vertex_array_object\n" );

			if ( GLW_HaveExtension( "GL_ATI_element_array", GLW_EXTENSIONS ) ) {
				if ( r_ati_element_array->integer ) {
					GLW_BIND( ElementPointerATI,       "glElementPointerATI" );
					GLW_BIND( DrawElementArrayATI,     "glDrawElementArrayATI" );
					GLW_BIND( DrawRangeElementArrayATI, "glDrawRangeElementArrayATI" );
					glConfig.ATIElementArray = 1;
					ri.Printf( PRINT_ALL, "...using GL_ATI_element_array\n" );
				} else {
					ri.Printf( PRINT_ALL, "...ignoring GL_ATI_element_array\n" );
				}
			} else {
				ri.Printf( PRINT_ALL, "...GL_ATI_element_array not found\n" );
			}
		} else {
			ri.Printf( PRINT_ALL, "...ignoring GL_ATI_vertex_array_object\n" );
		}
	} else {
		ri.Printf( PRINT_ALL, "...GL_ATI_vertex_array_object not found\n" );
	}

	glConfig.ATIFragmentShader = 0;
	if ( GLW_HaveExtension( "GL_ATI_fragment_shader", GLW_EXTENSIONS ) ) {
		if ( r_ati_fragment_shader->integer ) {
			GLW_BIND( GenFragmentShadersATI,   "glGenFragmentShadersATI" );
			GLW_BIND( BindFragmentShaderATI,   "glBindFragmentShaderATI" );
			GLW_BIND( DeleteFragmentShaderATI, "glDeleteFragmentShaderATI" );
			GLW_BIND( BeginFragmentShaderATI,  "glBeginFragmentShaderATI" );
			GLW_BIND( EndFragmentShaderATI,    "glEndFragmentShaderATI" );
			GLW_BIND( PassTexCoordATI,         "glPassTexCoordATI" );
			GLW_BIND( SampleMapATI,            "glSampleMapATI" );
			GLW_BIND( ColorFragmentOp1ATI,     "glColorFragmentOp1ATI" );
			GLW_BIND( ColorFragmentOp2ATI,     "glColorFragmentOp2ATI" );
			GLW_BIND( ColorFragmentOp3ATI,     "glColorFragmentOp3ATI" );
			GLW_BIND( AlphaFragmentOp1ATI,     "glAlphaFragmentOp1ATI" );
			GLW_BIND( AlphaFragmentOp2ATI,     "glAlphaFragmentOp2ATI" );
			GLW_BIND( AlphaFragmentOp3ATI,     "glAlphaFragmentOp3ATI" );
			GLW_BIND( SetFragmentShaderConstantATI, "glSetFragmentShaderConstantATI" );
			glConfig.ATIFragmentShader = 1;
			ri.Printf( PRINT_ALL, "...using GL_ATI_fragment_shader\n" );
		} else {
			ri.Printf( PRINT_ALL, "...ignoring GL_ATI_fragment_shader\n" );
		}
	} else {
		ri.Printf( PRINT_ALL, "...GL_ATI_fragment_shader not found\n" );
	}

	if ( GLW_HaveExtension( "GL_EXT_texture_filter_anisotropic", GLW_EXTENSIONS ) ) {
		if ( r_ext_texture_filter_anisotropic->integer ) {
			glConfig.anisotropicAvailable = 0;
			ri.Printf( PRINT_ALL,
				"...ignoring GL_EXT_texture_filter_anisotropic\n" );
			ri.Cvar_Set( "r_ext_texture_filter_anisotropic", "0" );
		} else {
			glConfig.anisotropicAvailable = 0;
			ri.Printf( PRINT_ALL,
				"...ignoring GL_EXT_texture_filter_anisotropic\n" );
			ri.Cvar_Set( "r_ext_texture_filter_anisotropic", "0" );
		}
	} else {
		ri.Cvar_Set( "r_ext_texture_filter_anisotropic", "0" );
	}
}

/* needs at least Windows 98 or Windows 2000 */
static qboolean GLW_CheckOSVersion( void ) {
	OSVERSIONINFOA	vinfo;

	vinfo.dwOSVersionInfoSize = sizeof( vinfo );
	if ( !GetVersionExA( &vinfo ) ) {
		ri.Printf( PRINT_ALL, "GLW_CheckOSVersion() - GetVersionEx failed\n" );
		return qfalse;
	}
	if ( vinfo.dwMajorVersion >= 5 ) {
		return qtrue;
	}
	if ( vinfo.dwMajorVersion != 4 ) {
		return qfalse;
	}
	if ( vinfo.dwPlatformId != VER_PLATFORM_WIN32_WINDOWS || vinfo.dwMinorVersion < 10 ) {
		return qfalse;
	}
	return qtrue;
}

static void PrintCDSError( int value ) {
	switch ( value ) {
	case DISP_CHANGE_RESTART:
		ri.Printf( PRINT_ALL, "restart required\n" );
		break;
	case DISP_CHANGE_BADPARAM:
		ri.Printf( PRINT_ALL, "bad param\n" );
		break;
	case DISP_CHANGE_BADFLAGS:
		ri.Printf( PRINT_ALL, "bad flags\n" );
		break;
	case DISP_CHANGE_FAILED:
		ri.Printf( PRINT_ALL, "DISP_CHANGE_FAILED\n" );
		break;
	case DISP_CHANGE_BADMODE:
		ri.Printf( PRINT_ALL, "bad mode\n" );
		break;
	case DISP_CHANGE_NOTUPDATED:
		ri.Printf( PRINT_ALL, "not updated\n" );
		break;
	default:
		ri.Printf( PRINT_ALL, "unknown error %d\n", value );
		break;
	}
}


static void GLW_CreatePFD( PIXELFORMATDESCRIPTOR *pPFD, int colorbits,
						   int depthbits, int stencilbits, qboolean stereo ) {
	PIXELFORMATDESCRIPTOR	src = {
		sizeof( PIXELFORMATDESCRIPTOR ),	/* size of this pfd */
		1,									/* version number */
		PFD_DRAW_TO_WINDOW |				/* support window */
		PFD_SUPPORT_OPENGL |				/* support OpenGL */
		PFD_DOUBLEBUFFER,					/* double buffered */
		PFD_TYPE_RGBA,						/* RGBA type */
		24,									/* 24-bit color depth */
		0, 0, 0, 0, 0, 0,					/* color bits ignored */
		0,									/* no alpha buffer */
		0,									/* shift bit ignored */
		0,									/* no accumulation buffer */
		0, 0, 0, 0,							/* accum bits ignored */
		24,									/* 24-bit z-buffer */
		8,									/* 8-bit stencil buffer */
		0,									/* no auxiliary buffer */
		PFD_MAIN_PLANE,						/* main layer */
		0,									/* reserved */
		0, 0, 0								/* layer masks ignored */
	};

	src.cColorBits	= (BYTE)colorbits;
	src.cDepthBits	= (BYTE)depthbits;
	src.cStencilBits = (BYTE)stencilbits;

	if ( stereo ) {
		ri.Printf( PRINT_ALL, "...attempting to use stereo\n" );
		src.dwFlags |= PFD_STEREO;
		glConfig.stereoEnabled = qtrue;
	} else {
		glConfig.stereoEnabled = qfalse;
	}

	*pPFD = src;
}

#define MAX_PFDS 1024

static int GLW_ChoosePFD( HDC hDC, PIXELFORMATDESCRIPTOR *pPFD ) {
	PIXELFORMATDESCRIPTOR	pfds[MAX_PFDS + 1];
	int		maxPFD = 0;
	int		i;
	int		bestMatch = 0;

	ri.Printf( PRINT_ALL, "...GLW_ChoosePFD( %d, %d, %d )\n",
		(int)pPFD->cColorBits, (int)pPFD->cDepthBits, (int)pPFD->cStencilBits );

	maxPFD = DescribePixelFormat( hDC, 1, sizeof( PIXELFORMATDESCRIPTOR ), &pfds[0] );
	if ( maxPFD > MAX_PFDS ) {
		ri.Printf( PRINT_WARNING, "...numPFDs > MAX_PFDS (%d > %d)\n",
			maxPFD, MAX_PFDS );
		maxPFD = MAX_PFDS;
	}

	ri.Printf( PRINT_ALL, "...%d PFDs found\n", maxPFD - 1 );

	for ( i = 1; i <= maxPFD; i++ ) {
		DescribePixelFormat( hDC, i, sizeof( PIXELFORMATDESCRIPTOR ), &pfds[i] );
	}

	for ( i = 1; i <= maxPFD; i++ ) {
		if ( ( pfds[i].dwFlags & PFD_GENERIC_FORMAT ) != 0 ) {
			if ( !RCVAR( glw_allowSoftwareGL )->integer ) {
				if ( RCVAR( r_verbose )->integer ) {
					ri.Printf( PRINT_ALL,
						"...PFD %d rejected, software acceleration\n", i );
				}
				continue;
			}
		}

		if ( RCVAR( r_verbose )->integer ) {
			ri.Printf( PRINT_ALL,
				"ChoosePFD: format %i: %i color %i depth %i stencil\n",
				i, (int)pfds[i].cColorBits, (int)pfds[i].cDepthBits,
				(int)pfds[i].cStencilBits );
		}

		if ( pfds[i].iPixelType != PFD_TYPE_RGBA ) {
			if ( RCVAR( r_verbose )->integer ) {
				ri.Printf( PRINT_ALL, "...PFD %d rejected, not RGBA\n", i );
			}
			continue;
		}

		if ( ( ( pfds[i].dwFlags & pPFD->dwFlags ) & pPFD->dwFlags ) != pPFD->dwFlags ) {
			if ( RCVAR( r_verbose )->integer ) {
				ri.Printf( PRINT_ALL,
					"...PFD %d rejected, improper flags (%x instead of %x)\n",
					i, pfds[i].dwFlags, pPFD->dwFlags );
			}
			continue;
		}

		if ( pfds[i].cDepthBits < 15 ) {
			if ( RCVAR( r_verbose )->integer ) {
				ri.Printf( PRINT_ALL,
					"...PFD %d rejected, insufficient depth bits (%d instead of %d)\n",
					i, (int)pfds[i].cDepthBits, (int)pPFD->cDepthBits );
			}
			continue;
		}

		if ( ( pfds[i].cStencilBits < 4 ) && ( pPFD->cStencilBits > 0 ) ) {
			if ( RCVAR( r_verbose )->integer ) {
				ri.Printf( PRINT_ALL,
					"...PFD %d rejected, insufficient stencil bits (%d instead of %d)\n",
					i, (int)pfds[i].cStencilBits, (int)pPFD->cStencilBits );
			}
			continue;
		}

		if ( bestMatch ) {
			if ( ( pfds[i].dwFlags & PFD_STEREO ) && ( !( pfds[bestMatch].dwFlags & PFD_STEREO ) ) &&
				 ( pPFD->dwFlags & PFD_STEREO ) ) {
				bestMatch = i;
				continue;
			}

			if ( !( pfds[i].dwFlags & PFD_STEREO ) && ( pfds[bestMatch].dwFlags & PFD_STEREO ) &&
				 ( pPFD->dwFlags & PFD_STEREO ) ) {
				bestMatch = i;
				continue;
			}

			if ( pfds[bestMatch].cColorBits != pPFD->cColorBits ) {
				if ( pfds[i].cColorBits == pPFD->cColorBits ) {
					bestMatch = i;
					continue;
				} else if ( pfds[i].cColorBits > pfds[bestMatch].cColorBits ) {
					bestMatch = i;
					continue;
				}
			}

			if ( pfds[bestMatch].cDepthBits != pPFD->cDepthBits ) {
				if ( pfds[i].cDepthBits == pPFD->cDepthBits ) {
					bestMatch = i;
					continue;
				} else if ( pfds[i].cDepthBits > pfds[bestMatch].cDepthBits ) {
					bestMatch = i;
					continue;
				}
			}

			if ( pfds[bestMatch].cStencilBits != pPFD->cStencilBits ) {
				if ( pfds[i].cStencilBits == pPFD->cStencilBits ) {
					bestMatch = i;
					continue;
				} else if ( ( pfds[i].cStencilBits > pfds[bestMatch].cStencilBits ) &&
							( pPFD->cStencilBits > 0 ) ) {
					bestMatch = i;
					continue;
				}
			}
		} else {
			bestMatch = i;
		}
	}

	if ( !bestMatch ) {
		return 0;
	}

	if ( ( pfds[bestMatch].dwFlags & PFD_GENERIC_FORMAT ) != 0 ) {
		if ( !RCVAR( glw_allowSoftwareGL )->integer ) {
			ri.Printf( PRINT_ALL, "...no hardware acceleration found\n" );
			return 0;
		} else {
			ri.Printf( PRINT_ALL, "...using software emulation\n" );
		}
	} else if ( pfds[bestMatch].dwFlags & PFD_GENERIC_ACCELERATED ) {
		ri.Printf( PRINT_ALL, "...MCD acceleration found\n" );
	} else {
		ri.Printf( PRINT_ALL, "...hardware acceleration found\n" );
	}

	*pPFD = pfds[bestMatch];

	return bestMatch;
}

static qboolean GLW_GetString( void ) {
	if ( !QGL_GetString( GL_VENDOR ) ) {
		ri.Printf( PRINT_ALL, "glGetString(GL_VENDOR) returned NULL\n" );
		return qfalse;
	}
	if ( !QGL_GetString( GL_RENDERER ) ) {
		ri.Printf( PRINT_ALL, "glGetString(GL_RENDERER) returned NULL\n" );
		return qfalse;
	}
	if ( !QGL_GetString( GL_VERSION ) ) {
		ri.Printf( PRINT_ALL, "glGetString(GL_VERSION) returned NULL\n" );
		return qfalse;
	}
	if ( !QGL_GetString( GL_EXTENSIONS ) ) {
		ri.Printf( PRINT_ALL, "glGetString(GL_EXTENSIONS) returned NULL\n" );
		return qfalse;
	}
	return qtrue;
}

static int GLW_MakeContext( PIXELFORMATDESCRIPTOR *pPFD ) {
	int		pixelformat;

	if ( !glw_state.pixelFormatSet ) {
		pixelformat = GLW_ChoosePFD( glw_state.hDC, pPFD );
		if ( !pixelformat ) {
			ri.Printf( PRINT_ALL, "...GLW_ChoosePFD failed\n" );
			return 1;
		}
		ri.Printf( PRINT_ALL, "...PIXELFORMAT %d selected\n", pixelformat );

		DescribePixelFormat( glw_state.hDC, pixelformat,
			sizeof( PIXELFORMATDESCRIPTOR ), pPFD );

		if ( !SetPixelFormat( glw_state.hDC, pixelformat, pPFD ) ) {
			ri.Printf( PRINT_ALL, "...SetPixelFormat failed\n", glw_state.hDC );
			return 1;
		}
		glw_state.pixelFormatSet = qtrue;
	}

	if ( !glw_state.hGLRC ) {
		ri.Printf( PRINT_ALL, "...creating GL context: " );
		glw_state.hGLRC = qwglCreateContext( glw_state.hDC );
		if ( !glw_state.hGLRC ) {
			ri.Printf( PRINT_ALL, "failed\n" );
			return 2;
		}
		ri.Printf( PRINT_ALL, "succeeded\n" );

		ri.Printf( PRINT_ALL, "...making context current: " );
		if ( !qwglMakeCurrent( glw_state.hDC, glw_state.hGLRC ) ) {
			qwglDeleteContext( glw_state.hGLRC );
			glw_state.hGLRC = NULL;
			ri.Printf( PRINT_ALL, "failed\n" );
			return 2;
		}
		ri.Printf( PRINT_ALL, "succeeded\n" );

		if ( !GLW_GetString() ) {
			qwglMakeCurrent( NULL, NULL );
			qwglDeleteContext( glw_state.hGLRC );
			glw_state.hGLRC = NULL;
			return 2;
		}
	}
	return 0;
}

static qboolean GLW_InitDriver( const char *drivername, int colorbits ) {
	int		tpfd;
	int		depthbits, stencilbits;
	int		maxTextureSize;

	ri.Printf( PRINT_ALL, "Initializing OpenGL driver\n" );

	if ( !glw_state.hDC ) {
		ri.Printf( PRINT_ALL, "...getting DC: " );
		glw_state.hDC = GetDC( (HWND)g_wv.hWnd );
		if ( !glw_state.hDC ) {
			ri.Printf( PRINT_ALL, "failed\n" );
			return qfalse;
		}
		ri.Printf( PRINT_ALL, "succeeded\n" );
	}

	if ( !colorbits ) {
		colorbits = glw_state.desktopBitsPixel;
	}

	if ( !RCVAR( r_depthbits )->integer ) {
		if ( colorbits > 16 ) {
			depthbits = 24;
		} else {
			depthbits = 16;
		}
	} else {
		depthbits = RCVAR( r_depthbits )->integer;
	}

	stencilbits = RCVAR( r_stencilbits )->integer;
	if ( depthbits < 24 ) {
		stencilbits = 0;
	}

	if ( !glw_state.pixelFormatSet ) {
		GLW_CreatePFD( &glw_pfd, colorbits, depthbits, stencilbits, qfalse );
		if ( ( tpfd = GLW_MakeContext( &glw_pfd ) ) != 0 ) {
			if ( tpfd == 2 ) {
				ri.Printf( PRINT_WARNING, "...failed hard\n" );
				return qfalse;
			}
			if ( RCVAR( r_colorbits )->integer == glw_state.desktopBitsPixel &&
				 stencilbits == 0 ) {
				ReleaseDC( (HWND)g_wv.hWnd, glw_state.hDC );
				glw_state.hDC = NULL;
				ri.Printf( PRINT_ALL, "...failed to find an appropriate PIXELFORMAT\n" );
				return qfalse;
			}
			if ( colorbits > glw_state.desktopBitsPixel ) {
				colorbits = glw_state.desktopBitsPixel;
			}
			GLW_CreatePFD( &glw_pfd, colorbits, depthbits, 0, qfalse );
			if ( GLW_MakeContext( &glw_pfd ) != 0 ) {
				if ( glw_state.hDC ) {
					ReleaseDC( (HWND)g_wv.hWnd, glw_state.hDC );
					glw_state.hDC = NULL;
				}
				ri.Printf( PRINT_ALL, "...failed to find an appropriate PIXELFORMAT\n" );
				return qfalse;
			}
		}
	}

	QGL_GetIntegerv( GL_MAX_TEXTURE_SIZE, &maxTextureSize );
	if ( glConfig.vidWidth > maxTextureSize || glConfig.vidHeight > maxTextureSize ) {
		if ( glw_state.hGLRC ) {
			qwglMakeCurrent( NULL, NULL );
			qwglDeleteContext( glw_state.hGLRC );
			glw_state.hGLRC = NULL;
		}
		if ( glw_state.hDC ) {
			ReleaseDC( (HWND)g_wv.hWnd, glw_state.hDC );
			glw_state.hDC = NULL;
		}
		glw_state.pixelFormatSet = qfalse;
		ri.Printf( PRINT_ALL,
			"video card cannot set mode %ix%i because GL_MAX_TEXTURE_SIZE is only %i\n",
			glConfig.vidWidth, glConfig.vidHeight, maxTextureSize );
		return qfalse;
	}

	glConfig.colorBits   = glw_pfd.cColorBits;
	glConfig.depthBits   = glw_pfd.cDepthBits;
	glConfig.stencilBits = glw_pfd.cStencilBits;
	return qtrue;
}

static qboolean GLW_CreateWindow( const char *drivername, int width, int height,
								  int colorbits, qboolean cdsFullscreen ) {
	RECT		r;
	WNDCLASS	wc;
	DWORD		stylebits, exstyle;
	int			x, y, w, h;
	cvar_t		*vid_xpos, *vid_ypos;

	if ( !s_classRegistered ) {
		memset( &wc, 0, sizeof( wc ) );

		wc.style			= 0;
		wc.lpfnWndProc		= glw_state.wndproc;
		wc.cbClsExtra		= 0;
		wc.cbWndExtra		= 0;
		wc.hInstance		= (HINSTANCE)g_wv.hInstance;
		wc.hIcon			= LoadIcon( (HINSTANCE)g_wv.hInstance,
										MAKEINTRESOURCE( 1 ) );
		wc.hCursor			= LoadCursor( NULL, IDC_ARROW );
		wc.hbrBackground	= CreateSolidBrush( RGB( 0, 0, 0 ) );
		wc.lpszMenuName		= NULL;
		wc.lpszClassName	= WINDOW_CLASS_NAME;

		if ( !RegisterClass( &wc ) ) {
			ri.Error( ERR_FATAL, "EXE_ERR_COULDNT_REGISTER_WINDOW" );
		}
		s_classRegistered = qtrue;
		ri.Printf( PRINT_ALL, "...registered window class\n" );
	}

	r.left	 = 0;
	r.top	 = 0;
	r.right	 = width;
	r.bottom = height;

	if ( cdsFullscreen ) {
		exstyle		= WS_EX_TOPMOST;
		stylebits	= WS_POPUP | WS_VISIBLE | WS_SYSMENU;
	} else {
		exstyle		= 0;
		stylebits	= WS_OVERLAPPED | WS_BORDER | WS_CAPTION | WS_VISIBLE |
					  WS_SYSMENU;
		AdjustWindowRect( &r, 0x10C80000, FALSE );
	}

	w = r.right - r.left;
	h = r.bottom - r.top;

	if ( cdsFullscreen ) {
		x = 0;
		y = 0;
	} else {
		vid_xpos = RCVAR( ri.Cvar_Get( "vid_xpos", "", 0 ) );
		vid_ypos = RCVAR( ri.Cvar_Get( "vid_ypos", "", 0 ) );
		x = vid_xpos->integer;
		y = vid_ypos->integer;

		if ( x < 0 ) { x = 0; }
		if ( y < 0 ) { y = 0; }

		if ( w < glw_state.desktopWidth && h < glw_state.desktopHeight ) {
			if ( x + w > glw_state.desktopWidth )  { x = glw_state.desktopWidth  - w; }
			if ( y + h > glw_state.desktopHeight ) { y = glw_state.desktopHeight - h; }
		}
	}

	if ( !g_wv.hWnd ) {
		g_wv.hWnd = CreateWindowEx( exstyle, WINDOW_CLASS_NAME,
			WINDOW_CLASS_NAME, stylebits, x, y, w, h,
			NULL, NULL, (HINSTANCE)g_wv.hInstance, NULL );

		if ( !g_wv.hWnd ) {
			ri.Error( ERR_FATAL, "EXE_ERR_COULDNT_CREATE_WINDOW" );
		}
		ShowWindow( (HWND)g_wv.hWnd, SW_SHOW );
		UpdateWindow( (HWND)g_wv.hWnd );
		ri.Printf( PRINT_ALL, "...created window@%d,%d (%dx%d)\n",
			x, y, w, h );
	} else {
		ri.Printf( PRINT_ALL,
			"...window already present, CreateWindowEx skipped\n" );
		MoveWindow( (HWND)g_wv.hWnd, x, y, w, h, FALSE );
		ri.Printf( PRINT_ALL, "...moved window to %d,%d (%dx%d)\n",
			x, y, w, h );
	}

	if ( !GLW_InitDriver( drivername, colorbits ) ) {
		ShowWindow( (HWND)g_wv.hWnd, SW_HIDE );
		DestroyWindow( (HWND)g_wv.hWnd );
		g_wv.hWnd = 0;
		return qfalse;
	}

	SetForegroundWindow( (HWND)g_wv.hWnd );
	SetFocus( (HWND)g_wv.hWnd );
	if ( g_splashWnd ) {
		ShowWindow( (HWND)g_splashWnd, SW_HIDE );
	}
	return qtrue;
}

static int GLW_SetMode( const char *drivername, int mode, int colorbits, qboolean cdsFullscreen ) {
	HDC			hDC;
	int			cdsRet;
	DEVMODE		dm;

	ri.Printf( PRINT_ALL, "...setting mode %d:", mode );
	if ( !R_GetModeInfo( &glConfig.vidWidth, &glConfig.vidHeight, &glConfig.windowAspect, mode ) ) {
		ri.Printf( PRINT_ALL, " invalid mode\n" );
		return RSERR_INVALID_MODE;
	}
	ri.Printf( PRINT_ALL, " %d %d %s\n", glConfig.vidWidth, glConfig.vidHeight,
		cdsFullscreen
			? ( RCVAR( r_displayRefresh )->integer
					? va( "FS (%i Hz)", RCVAR( r_displayRefresh )->integer )
					: "FS" )
			: "W" );

	hDC = GetDC( GetDesktopWindow() );
	glw_state.desktopBitsPixel = GetDeviceCaps( hDC, BITSPIXEL );
	glw_state.desktopWidth     = GetDeviceCaps( hDC, HORZRES );
	glw_state.desktopHeight    = GetDeviceCaps( hDC, VERTRES );
	ReleaseDC( GetDesktopWindow(), hDC );

	if ( glw_state.desktopBitsPixel < 15 || glw_state.desktopBitsPixel == 24 ) {
		/* verify desktop bit depth */
		if ( colorbits == 0 || ( !cdsFullscreen && colorbits >= 15 ) ) {
			if ( MessageBox( NULL,
					(const char *)Win_LocalizeRef( "WIN_COLORDEPTH_WARN_BODY" ),
					(const char *)Win_LocalizeRef( "WIN_COLORDEPTH_WARN_TITLE" ),
					MB_OKCANCEL | MB_ICONEXCLAMATION ) != IDOK ) {
				return RSERR_INVALID_MODE;
			}
		}
	}

	if ( cdsFullscreen ) {
		memset( &dm, 0, sizeof( dm ) );

		dm.dmSize = sizeof( dm );

		dm.dmPelsWidth  = glConfig.vidWidth;
		dm.dmPelsHeight = glConfig.vidHeight;
		dm.dmFields     = DM_PELSWIDTH | DM_PELSHEIGHT;

		if ( RCVAR( r_displayRefresh )->integer != 0 ) {
			dm.dmDisplayFrequency = RCVAR( r_displayRefresh )->integer;
			dm.dmFields |= DM_DISPLAYFREQUENCY;
		}

		if ( colorbits != 0 ) {
			dm.dmBitsPerPel = colorbits;
			dm.dmFields |= DM_BITSPERPEL;
			ri.Printf( PRINT_ALL, "...using colorbits of %d\n", colorbits );
		} else {
			ri.Printf( PRINT_ALL, "...using desktop display depth of %d\n",
				glw_state.desktopBitsPixel );
		}

		if ( glw_state.cdsFullscreen ) {
			ri.Printf( PRINT_ALL, "...already fullscreen, avoiding redundant CDS\n" );

			if ( !GLW_CreateWindow( drivername, glConfig.vidWidth, glConfig.vidHeight, colorbits, qtrue ) ) {
				ri.Printf( PRINT_ALL, "...restoring display settings\n" );
				ChangeDisplaySettings( 0, 0 );
				return RSERR_INVALID_MODE;
			}
		} else {
			ri.Printf( PRINT_ALL, "...calling CDS: " );

			if ( ( cdsRet = ChangeDisplaySettings( &dm, CDS_FULLSCREEN ) ) == DISP_CHANGE_SUCCESSFUL ) {
				ri.Printf( PRINT_ALL, "ok\n" );

				if ( !GLW_CreateWindow( drivername, glConfig.vidWidth, glConfig.vidHeight, colorbits, qtrue ) ) {
					ri.Printf( PRINT_ALL, "...restoring display settings\n" );
					ChangeDisplaySettings( 0, 0 );
					return RSERR_INVALID_MODE;
				}

				glw_state.cdsFullscreen = qtrue;
			} else {
				DEVMODE		devmode;
				int			modeNum;

				ri.Printf( PRINT_ALL, "failed, " );

				PrintCDSError( cdsRet );

				ri.Printf( PRINT_ALL, "...trying next higher resolution:" );

				for ( modeNum = 0; ; modeNum++ ) {
					if ( !EnumDisplaySettings( NULL, modeNum, &devmode ) ) {
						modeNum = -1;
						break;
					}
					if ( devmode.dmPelsWidth >= (DWORD)glConfig.vidWidth
						&& devmode.dmPelsHeight >= (DWORD)glConfig.vidHeight
						&& devmode.dmBitsPerPel >= 15 ) {
						break;
					}
				}

				if ( modeNum != -1 &&
					 ( cdsRet = ChangeDisplaySettings( &devmode, CDS_FULLSCREEN ) ) == DISP_CHANGE_SUCCESSFUL ) {
					ri.Printf( PRINT_ALL, " ok\n" );
					if ( !GLW_CreateWindow( drivername, glConfig.vidWidth, glConfig.vidHeight, colorbits, qtrue ) ) {
						ri.Printf( PRINT_ALL, "...restoring display settings\n" );
						ChangeDisplaySettings( 0, 0 );
						return RSERR_INVALID_MODE;
					}
					glw_state.cdsFullscreen = qtrue;
				} else {
					ri.Printf( PRINT_ALL, " failed, " );

					PrintCDSError( cdsRet );

					ri.Printf( PRINT_ALL, "...restoring display settings\n" );
					ChangeDisplaySettings( 0, 0 );

					glw_state.cdsFullscreen = qfalse;
					glConfig.isFullscreen = qfalse;
					if ( !GLW_CreateWindow( drivername, glConfig.vidWidth, glConfig.vidHeight, colorbits, qfalse ) ) {
						return RSERR_INVALID_MODE;
					}
					if ( g_wv.hWnd ) {
						if ( glw_state.hGLRC ) {
							qwglMakeCurrent( NULL, NULL );
							qwglDeleteContext( glw_state.hGLRC );
							glw_state.hGLRC = NULL;
						}
						ShowWindow( (HWND)g_wv.hWnd, SW_HIDE );
						DestroyWindow( (HWND)g_wv.hWnd );
						g_wv.hWnd = 0;
						glw_state.pixelFormatSet = qfalse;
					}
					return RSERR_INVALID_FULLSCREEN;
				}
			}
		}
	} else {
		if ( glw_state.cdsFullscreen ) {
			ChangeDisplaySettings( 0, 0 );
		}

		glw_state.cdsFullscreen = qfalse;
		if ( !GLW_CreateWindow( drivername, glConfig.vidWidth, glConfig.vidHeight, colorbits, qfalse ) ) {
			return RSERR_INVALID_MODE;
		}
	}

	memset( &dm, 0, sizeof( dm ) );
	dm.dmSize = sizeof( dm );
	if ( EnumDisplaySettings( NULL, ENUM_CURRENT_SETTINGS, &dm ) ) {
		glConfig.displayFrequency = dm.dmDisplayFrequency;
	}

	glConfig.isFullscreen = cdsFullscreen;

	return RSERR_OK;
}

/*
======================
GLW_SetModeAndReport
======================
*/
static qboolean GLW_SetModeAndReport( const char *drivername, int mode, int colorbits,
									  qboolean cdsFullscreen ) {
	int		err;

	err = GLW_SetMode( drivername, mode, colorbits, cdsFullscreen );
	switch ( err ) {
	case RSERR_INVALID_FULLSCREEN:
		ri.Printf( PRINT_ALL,
			"...WARNING: fullscreen unavailable in this mode\n" );
		return qfalse;
	case RSERR_INVALID_MODE:
		ri.Printf( PRINT_ALL,
			"...WARNING: could not set the given mode (%d)\n", mode );
		return qfalse;
	default:
		break;
	}
	return qtrue;
}

static qboolean GLW_StartDriverAndSetMode( const char *drivername ) {
	char	buffer[1024];
	char	*p;

	strncpy( buffer, drivername, sizeof( buffer ) - 1 );
	buffer[sizeof( buffer ) - 1] = '\0';
	for ( p = buffer; *p; p++ ) {
		*p = (char)tolower( *p );
	}

	if ( QCL_Init( buffer ) ) {
		if ( GLW_SetModeAndReport( drivername, RCVAR( r_mode )->integer,
								   RCVAR( r_colorbits )->integer,
								   RCVAR( r_fullscreen )->integer ) ) {
			return qtrue;
		}
	}
	QGL_Shutdown();
	return qfalse;
}

/*
=====================
GLW_TryFallbackMode

Only modes below the current r_mode are tried.
=====================
*/
static qboolean GLW_TryFallbackMode( int mode, const char *name ) {
	char	buf[4];

	if ( RCVAR( r_mode )->integer > mode ) {
		_itoa( mode, buf, 10 );
		ri.Printf( PRINT_ALL,
			"Forcing %s resolution to allow OpenGL to run in fullscreen\n", name );
		ri.Cvar_Set( "r_mode", buf );
		ri.Cvar_Get( "r_mode", "3", 0x20 );
		if ( GLW_StartDriverAndSetMode( "opengl32" ) ) {
			return qtrue;
		}
	}
	return qfalse;
}

/*
=================
GLW_LoadOpenGL

Retries with r_displayRefresh forced to 0, then r_mode 9/6/4/3, and raises
EXE_ERR_COULDNT_LOAD_OPENGL only when every attempt has failed.
=================
*/
static void GLW_LoadOpenGL( void ) {
	if ( GLW_StartDriverAndSetMode( "opengl32" ) ) {
		return;
	}
	if ( RCVAR( r_displayRefresh )->integer ) {
		ri.Printf( PRINT_ALL,
			"Forcing default value for r_displayRefresh to allow OpenGL to run in fullscreen\n" );
		ri.Cvar_Set( "r_displayRefresh", "0" );
		ri.Cvar_Get( "r_displayRefresh", "0", 0x20 );
		if ( GLW_StartDriverAndSetMode( "opengl32" ) ) {
			return;
		}
	}
	if ( GLW_TryFallbackMode( 9, "1600x1200" ) ) {
		return;
	}
	if ( GLW_TryFallbackMode( 6, "1024x768" ) ) {
		return;
	}
	if ( GLW_TryFallbackMode( 4, "800x600" ) ) {
		return;
	}
	if ( GLW_TryFallbackMode( 3, "640x480" ) ) {
		return;
	}
	ri.Error( ERR_FATAL, "EXE_ERR_COULDNT_LOAD_OPENGL" );
}

#define GLW_CSV_MAX_CVARS   1024
#define GLW_CSV_MAX_VALUE   64

/*
=================
GLW_ApplyGLCSV

gl.csv hardware auto-config.  Row 1 is "renderer" followed by cvar names; every
later row starts with a GL_RENDERER prefix.  The row with the longest prefix that
matches (case-insensitive) sets each column's cvar.
=================
*/
static void GLW_ApplyGLCSV( void ) {
	cvar_t	*cvars[GLW_CSV_MAX_CVARS];
	char	vals[GLW_CSV_MAX_CVARS][GLW_CSV_MAX_VALUE];
	char	*buf;
	char	*data_p;
	char	*tok;
	int		numCvars;
	int		bestLen;
	int		len;
	int		c;
	size_t	valLen;

	if ( r_skip_auto_config->integer ) {
		return;
	}
	if ( ri.FS_ReadFile( "gl.csv", (void **)&buf ) < 0 ) {
		return;
	}

	Com_BeginParseSession( "gl.csv" );
	parseInfo->csv = qtrue;
	data_p = buf;

	tok = Com_Parse( &data_p );
	if ( !*tok || _stricmp( tok, "renderer" ) ) {
		ri.Error( ERR_FATAL, "first column of gl.csv must be called 'renderer'" );
	}

	numCvars = 0;
	for ( ;; ) {
		tok = Com_ParseOnLine( &data_p );
		if ( !*tok ) {
			break;
		}
		if ( (unsigned)numCvars >= GLW_CSV_MAX_CVARS ) {
			ri.Error( ERR_FATAL, "more than %i cvars in gl.csv", GLW_CSV_MAX_CVARS );
		}
		cvars[numCvars] = (cvar_t *)ri.Cvar_FindVar( tok );
		if ( !cvars[numCvars] ) {
			ri.Error( ERR_FATAL, "cvar %s mentioned in gl.csv does not exist", tok );
		}
		numCvars++;
	}

	bestLen = 0;
	for ( ;; ) {
		tok = Com_Parse( &data_p );
		if ( !*tok ) {
			break;
		}
		for ( len = 0; tok[len]; len++ ) {
			if ( tolower( tok[len] ) !=
				 tolower( ( (const unsigned char *)glConfig.renderer_string )[len] ) ) {
				goto nextRow;
			}
		}
		if ( bestLen < len ) {
			bestLen = len;
			for ( c = 0; c < numCvars; c++ ) {
				tok = Com_ParseOnLine( &data_p );
				valLen = strlen( tok );
				if ( valLen >= GLW_CSV_MAX_VALUE ) {
					ri.Error( ERR_FATAL, "cvar '%s' value '%s' len %i > %i",
						cvars[c]->name, tok, (int)valLen, GLW_CSV_MAX_VALUE - 1 );
				}
				memcpy( vals[c], tok, valLen + 1 );
			}
		}
nextRow:
		Com_SkipRestOfLine( &data_p );
	}

	Com_EndParseSession();
	ri.FS_FreeFile( buf );

	if ( bestLen > 0 ) {
		for ( c = 0; c < numCvars; c++ ) {
			ri.Cvar_Set( cvars[c]->name, vals[c] );
			ri.Cvar_Get( cvars[c]->name, cvars[c]->resetString, cvars[c]->flags );
		}
	}
}

void GLimp_Init( void ) {
	cvar_t	*lastValidRenderer;
	cvar_t	*cv;

	lastValidRenderer = (cvar_t *)ri.Cvar_Get( "r_lastValidRenderer",
											   "(uninitialized)", 1 );

	ri.Printf( PRINT_ALL, "Initializing OpenGL subsystem\n" );

	if ( !GLW_CheckOSVersion() ) {
		ri.Error( ERR_FATAL, "EXE_ERR_BAD_WINDOWS_VER" );
	}

	cv = (cvar_t *)ri.Cvar_Get( "win_hinstance", "", 0 );
	sscanf( cv->string, "%i", (int *)&g_wv.hInstance );

	cv = (cvar_t *)ri.Cvar_Get( "win_wndproc", "", 0 );
	sscanf( cv->string, "%i", (int *)&glw_state.wndproc );

	glw_allowSoftwareGL = (int)ri.Cvar_Get( "r_allowSoftwareGL", "0", 0x20 );

	GLW_LoadOpenGL();

	glConfig.vendor_string     = (char *)QGL_GetString( GL_VENDOR );
	glConfig.renderer_string   = (char *)QGL_GetString( GL_RENDERER );
	glConfig.version_string    = (char *)QGL_GetString( GL_VERSION );
	glConfig.extensions_string = (char *)QGL_GetString( GL_EXTENSIONS );

	dllwglGetExtensionsStringEXT = (const char * (WINAPI *)( void ))
		qwglGetProcAddress( "wglGetExtensionsStringEXT" );
	qwglGetExtensionsStringEXT = dllwglGetExtensionsStringEXT;
	if ( qwglGetExtensionsStringEXT ) {
		glConfig.wextensions_string = (char *)qwglGetExtensionsStringEXT();
	}

	GLW_ApplyGLCSV();

	if ( !lastValidRenderer->string || !glConfig.renderer_string ||
		 Q_stricmpn( lastValidRenderer->string,
					 (const char *)glConfig.renderer_string, 99999 ) ) {
		ri.Cvar_Set( "r_textureMode", "GL_LINEAR_MIPMAP_NEAREST" );
	}
	ri.Cvar_Set( "r_lastValidRenderer", (const char *)glConfig.renderer_string );

	GLW_InitExtensions();
	WG_CheckHardwareGamma();
}

void GLimp_EndFrame( void ) {
	if ( RCVAR( r_swapInterval )->modified ) {
		RCVAR( r_swapInterval )->modified = qfalse;
		if ( !glConfig.stereoEnabled && qwglSwapIntervalEXT ) {
			qwglSwapIntervalEXT( RCVAR( r_swapInterval )->integer );
		}
	}

	if ( !RCVAR( r_drawBuffer )->string ||
		 Q_stricmpn( RCVAR( r_drawBuffer )->string, "GL_FRONT", 99999 ) ) {
		if ( glConfig.NVVertexArrayRange ) {
			qglFlushVertexArrayRangeNV();
		}
		SwapBuffers( glw_state.hDC );
	}

	/* check logging */
	{
		int logFile = r_logFile->integer;

		QGL_EnableDrawProfiling( ( !logFile && !r_debugGLErrors->integer &&
								   r_profileDrawElements->integer ) ? qtrue : qfalse );
		QGL_EnableErrorChecking( ( !logFile && r_debugGLErrors->integer ) ? qtrue : qfalse );
		QGL_EnableLogging( logFile );
	}
}

void GLimp_Shutdown( void ) {
	const char			*success[] = { "failed", "success" };
	int					retVal;

	if ( !qwglMakeCurrent ) {
		return;
	}

	ri.Printf( PRINT_ALL, "Shutting down OpenGL subsystem\n" );

	WG_RestoreGamma();

	if ( qwglMakeCurrent ) {
		retVal = qwglMakeCurrent( NULL, NULL ) != 0;
		ri.Printf( PRINT_ALL, "...wglMakeCurrent( NULL, NULL ): %s\n",
			success[retVal] );
	}

	if ( glw_state.hGLRC ) {
		retVal = qwglDeleteContext( glw_state.hGLRC ) != 0;
		ri.Printf( PRINT_ALL, "...deleting GL context: %s\n",
			success[retVal] );
		glw_state.hGLRC = NULL;
	}

	if ( glw_state.hDC ) {
		retVal = ReleaseDC( (HWND)g_wv.hWnd, glw_state.hDC ) != 0;
		ri.Printf( PRINT_ALL, "...releasing DC: %s\n", success[retVal] );
		glw_state.hDC = NULL;
	}

	if ( g_wv.hWnd ) {
		ri.Printf( PRINT_ALL, "...destroying window\n" );
		ShowWindow( (HWND)g_wv.hWnd, SW_HIDE );
		DestroyWindow( (HWND)g_wv.hWnd );
		g_wv.hWnd = 0;
		glw_state.pixelFormatSet = qfalse;

#ifdef SINGLEPLAYER
		if ( g_splashWnd )
#else
		if ( !com_dedicated->integer && g_splashWnd )
#endif
		{
			ShowWindow( (HWND)g_splashWnd, SW_SHOW );
			UpdateWindow( (HWND)g_splashWnd );
		}
	}

	/* the QGL log file */
	if ( glw_state.log_fp ) {
		fclose( glw_state.log_fp );
		glw_state.log_fp = NULL;
	}

	if ( glw_state.cdsFullscreen ) {
		ri.Printf( PRINT_ALL, "...resetting display\n" );
		ChangeDisplaySettings( NULL, 0 );
		glw_state.cdsFullscreen = qfalse;
	}

	QGL_Shutdown();

	memset( &glConfig, 0, sizeof( glConfig ) );
	memset( &glState, 0, sizeof( glState ) );
}
