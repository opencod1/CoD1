#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <time.h>

#include "../qcommon/qcommon.h"

#define QGL_OWNER
#include "../renderer/qgl.h"
#include "win_wgl.h"
#include "../renderer/tr_public.h"
#include "../renderer/tr_local.h"

/* qglX = dllX = GetProcAddress( "glX" ) */
#define QGL_BIND_GL( n ) \
	( *(PROC *)&dll##n = GetProcAddress( glw_state.hinstOpenGL, "gl" #n ), qgl##n = dll##n )
#define QGL_BIND_WGL( n ) \
	( *(PROC *)&dllwgl##n = GetProcAddress( glw_state.hinstOpenGL, "wgl" #n ), qwgl##n = dllwgl##n )

/* entry points that are not in qgl_entries.h */
DECLARE_HANDLE( HPBUFFERARB );

/* fetched by GLimp_Init */
const char  *( WINAPI * dllwglGetExtensionsStringEXT )( void );

static void  ( QGLAPI * qglMultiTexCoord2fARB )( GLenum target, GLfloat s, GLfloat t );
static BOOL  ( WINAPI * qwglGetPixelFormatAttribivARB )( HDC, int, int, UINT, const int *, int * );
static BOOL  ( WINAPI * qwglGetPixelFormatAttribfvARB )( HDC, int, int, UINT, const int *, FLOAT * );
static BOOL  ( WINAPI * qwglChoosePixelFormatARB )( HDC, const int *, const FLOAT *, UINT, int *, UINT * );
static HPBUFFERARB ( WINAPI * qwglCreatePbufferARB )( HDC, int, int, int, const int * );
static HDC   ( WINAPI * qwglGetPbufferDCARB )( HPBUFFERARB );
static int   ( WINAPI * qwglReleasePbufferDCARB )( HPBUFFERARB, HDC );
static BOOL  ( WINAPI * qwglDestroyPbufferARB )( HPBUFFERARB );
static BOOL  ( WINAPI * qwglQueryPbufferARB )( HPBUFFERARB, int, int * );
static BOOL  ( WINAPI * qwglBindTexImageARB )( HPBUFFERARB, int );
static BOOL  ( WINAPI * qwglReleaseTexImageARB )( HPBUFFERARB, int );
static BOOL  ( WINAPI * qwglSetPbufferAttribARB )( HPBUFFERARB, const int * );

static void  ( QGLAPI * dllMultiTexCoord2fARB )( GLenum target, GLfloat s, GLfloat t );
static BOOL  ( WINAPI * dllwglGetPixelFormatAttribivARB )( HDC, int, int, UINT, const int *, int * );
static BOOL  ( WINAPI * dllwglGetPixelFormatAttribfvARB )( HDC, int, int, UINT, const int *, FLOAT * );
static BOOL  ( WINAPI * dllwglChoosePixelFormatARB )( HDC, const int *, const FLOAT *, UINT, int *, UINT * );
static HPBUFFERARB ( WINAPI * dllwglCreatePbufferARB )( HDC, int, int, int, const int * );
static HDC   ( WINAPI * dllwglGetPbufferDCARB )( HPBUFFERARB );
static int   ( WINAPI * dllwglReleasePbufferDCARB )( HPBUFFERARB, HDC );
static BOOL  ( WINAPI * dllwglDestroyPbufferARB )( HPBUFFERARB );
static BOOL  ( WINAPI * dllwglQueryPbufferARB )( HPBUFFERARB, int, int * );
static BOOL  ( WINAPI * dllwglBindTexImageARB )( HPBUFFERARB, int );
static BOOL  ( WINAPI * dllwglReleaseTexImageARB )( HPBUFFERARB, int );
static BOOL  ( WINAPI * dllwglSetPbufferAttribARB )( HPBUFFERARB, const int * );

/* The extension entries: these, then the core ones of qgl_entries.h, then the
   tail below. */
#define QGL_LOG_EXT_ENTRIES( GL, WGL ) \
	GL( MultiTexCoord2fARB ) \
	GL( ActiveTextureARB ) \
	GL( ClientActiveTextureARB ) \
	GL( LockArraysEXT ) \
	GL( UnlockArraysEXT ) \
	GL( PNTrianglesiATI ) \
	GL( PNTrianglesfATI ) \
	GL( DrawRangeElementsEXT ) \
	GL( CompressedTexImage3DARB ) \
	GL( CompressedTexImage2DARB ) \
	GL( CompressedTexImage1DARB ) \
	GL( CompressedTexSubImage3DARB ) \
	GL( CompressedTexSubImage2DARB ) \
	GL( CompressedTexSubImage1D ) \
	GL( GetCompressedTexImage ) \
	GL( BindBufferARB ) \
	GL( DeleteBuffersARB ) \
	GL( GenBuffersARB ) \
	GL( IsBufferARB ) \
	GL( BufferDataARB ) \
	GL( BufferSubDataARB ) \
	GL( GetBufferSubDataARB ) \
	GL( MapBufferARB ) \
	GL( UnmapBufferARB ) \
	GL( GetBufferParameterivARB ) \
	GL( GetBufferPointervARB ) \
	GL( NewObjectBufferATI ) \
	GL( IsObjectBufferATI ) \
	GL( UpdateObjectBufferATI ) \
	GL( GetObjectBufferfvATI ) \
	GL( GetObjectBufferivATI ) \
	GL( FreeObjectBufferATI ) \
	GL( ArrayObjectATI ) \
	GL( GetArrayObjectfvATI ) \
	GL( GetArrayObjectivATI ) \
	GL( VariantArrayObjectATI ) \
	GL( GetVariantArrayObjectfvATI ) \
	GL( GetVariantArrayObjectivATI ) \
	GL( ElementPointerATI ) \
	GL( DrawElementArrayATI ) \
	GL( DrawRangeElementArrayATI ) \
	GL( FlushVertexArrayRangeNV ) \
	GL( VertexArrayRangeNV ) \
	WGL( AllocateMemoryNV ) \
	WGL( FreeMemoryNV ) \
	GL( DeleteFencesNV ) \
	GL( GenFencesNV ) \
	GL( IsFenceNV ) \
	GL( TestFenceNV ) \
	GL( GetFenceivNV ) \
	GL( FinishFenceNV ) \
	GL( SetFenceNV ) \
	GL( CombinerParameterfvNV ) \
	GL( CombinerParameterfNV ) \
	GL( CombinerParameterivNV ) \
	GL( CombinerParameteriNV ) \
	GL( CombinerInputNV ) \
	GL( CombinerOutputNV ) \
	GL( FinalCombinerInputNV ) \
	GL( GetCombinerInputParameterfvNV ) \
	GL( GetCombinerInputParameterivNV ) \
	GL( GetCombinerOutputParameterfvNV ) \
	GL( GetCombinerOutputParameterivNV ) \
	GL( GetFinalCombinerInputParameterfvNV ) \
	GL( GetFinalCombinerInputParameterivNV ) \
	GL( CombinerStageParameterfvNV ) \
	GL( GetCombinerStageParameterfvNV ) \
	GL( GenFragmentShadersATI ) \
	GL( BindFragmentShaderATI ) \
	GL( DeleteFragmentShaderATI ) \
	GL( BeginFragmentShaderATI ) \
	GL( EndFragmentShaderATI ) \
	GL( PassTexCoordATI ) \
	GL( SampleMapATI ) \
	GL( ColorFragmentOp1ATI ) \
	GL( ColorFragmentOp2ATI ) \
	GL( ColorFragmentOp3ATI ) \
	GL( AlphaFragmentOp1ATI ) \
	GL( AlphaFragmentOp2ATI ) \
	GL( AlphaFragmentOp3ATI ) \
	GL( SetFragmentShaderConstantATI ) \
	GL( VertexAttrib1sARB ) \
	GL( VertexAttrib1fARB ) \
	GL( VertexAttrib1dARB ) \
	GL( VertexAttrib2sARB ) \
	GL( VertexAttrib2fARB ) \
	GL( VertexAttrib2dARB ) \
	GL( VertexAttrib3sARB ) \
	GL( VertexAttrib3fARB ) \
	GL( VertexAttrib3dARB ) \
	GL( VertexAttrib4sARB ) \
	GL( VertexAttrib4fARB ) \
	GL( VertexAttrib4dARB ) \
	GL( VertexAttrib4NubARB ) \
	GL( VertexAttrib1svARB ) \
	GL( VertexAttrib1fvARB ) \
	GL( VertexAttrib1dvARB ) \
	GL( VertexAttrib2svARB ) \
	GL( VertexAttrib2fvARB ) \
	GL( VertexAttrib2dvARB ) \
	GL( VertexAttrib3svARB ) \
	GL( VertexAttrib3fvARB ) \
	GL( VertexAttrib3dvARB ) \
	GL( VertexAttrib4bvARB ) \
	GL( VertexAttrib4svARB ) \
	GL( VertexAttrib4ivARB ) \
	GL( VertexAttrib4ubvARB ) \
	GL( VertexAttrib4usvARB ) \
	GL( VertexAttrib4uivARB ) \
	GL( VertexAttrib4fvARB ) \
	GL( VertexAttrib4dvARB ) \
	GL( VertexAttrib4NbvARB ) \
	GL( VertexAttrib4NsvARB ) \
	GL( VertexAttrib4NivARB ) \
	GL( VertexAttrib4NubvARB ) \
	GL( VertexAttrib4NusvARB ) \
	GL( VertexAttrib4NuivARB ) \
	GL( VertexAttribPointerARB ) \
	GL( EnableVertexAttribArrayARB ) \
	GL( DisableVertexAttribArrayARB ) \
	GL( ProgramStringARB ) \
	GL( BindProgramARB ) \
	GL( DeleteProgramsARB ) \
	GL( GenProgramsARB ) \
	GL( ProgramEnvParameter4fARB ) \
	GL( ProgramEnvParameter4dARB ) \
	GL( ProgramEnvParameter4fvARB ) \
	GL( ProgramEnvParameter4dvARB ) \
	GL( ProgramLocalParameter4fARB ) \
	GL( ProgramLocalParameter4dARB ) \
	GL( ProgramLocalParameter4fvARB ) \
	GL( ProgramLocalParameter4dvARB ) \
	GL( GetProgramEnvParameterfvARB ) \
	GL( GetProgramEnvParameterdvARB ) \
	GL( GetProgramLocalParameterfvARB ) \
	GL( GetProgramLocalParameterdvARB ) \
	GL( GetProgramivARB ) \
	GL( GetProgramStringARB ) \
	GL( GetVertexAttribdvARB ) \
	GL( GetVertexAttribfvARB ) \
	GL( GetVertexAttribivARB ) \
	GL( GetVertexAttribPointervARB ) \
	GL( IsProgramARB )

#define QGL_LOG_TAIL_ENTRIES( GL, WGL ) \
	WGL( GetExtensionsStringEXT ) \
	WGL( SwapIntervalEXT ) \
	WGL( GetPixelFormatAttribivARB ) \
	WGL( GetPixelFormatAttribfvARB ) \
	WGL( ChoosePixelFormatARB ) \
	WGL( CreatePbufferARB ) \
	WGL( GetPbufferDCARB ) \
	WGL( ReleasePbufferDCARB ) \
	WGL( DestroyPbufferARB ) \
	WGL( QueryPbufferARB ) \
	WGL( BindTexImageARB ) \
	WGL( ReleaseTexImageARB ) \
	WGL( SetPbufferAttribARB )

#define QGL_EXTRA_NULL_GL( n )      dll##n    = NULL; qgl##n  = NULL;
#define QGL_EXTRA_NULL_WGL( n )     dllwgl##n = NULL; qwgl##n = NULL;

void QGL_Shutdown( void ) {
	ri.Printf( PRINT_ALL, "...shutting down QGL\n" );

	if ( glw_state.hinstOpenGL ) {
		ri.Printf( PRINT_ALL, "...unloading OpenGL DLL\n" );
		FreeLibrary( glw_state.hinstOpenGL );
	}
	glw_state.hinstOpenGL = NULL;

	QGL_LOG_EXT_ENTRIES( QGL_EXTRA_NULL_GL, QGL_EXTRA_NULL_WGL )
#define QGL_CORE_GL( n )    dll##n    = NULL; qgl##n  = NULL;
#define QGL_CORE_WGL( n )   dllwgl##n = NULL; qwgl##n = NULL;
#include "../renderer/qgl_entries.h"
	QGL_LOG_TAIL_ENTRIES( QGL_EXTRA_NULL_GL, QGL_EXTRA_NULL_WGL )
}

qboolean QCL_Init( const char *dllname ) {
	char	systemDir[1024];
	char	displayPath[1024];

	GetSystemDirectory( systemDir, sizeof( systemDir ) );

	ri.Printf( PRINT_ALL, "...initializing QGL\n" );

	if ( dllname[0] != '!' && strstr( "dllname", ".dll" ) == NULL ) {
		Com_sprintf( displayPath, sizeof( displayPath ), "%s\\%s",
					 systemDir, dllname );
	} else {
		strncpy( displayPath, dllname, sizeof( displayPath ) - 1 );
		displayPath[sizeof( displayPath ) - 1] = '\0';
	}

	ri.Printf( PRINT_ALL, "...calling LoadLibrary( '%s.dll' ): ",
			   displayPath );

	glw_state.hinstOpenGL = LoadLibrary( dllname );
	if ( !glw_state.hinstOpenGL ) {
		ri.Printf( PRINT_ALL, "failed\n" );
		return qfalse;
	}
	ri.Printf( PRINT_ALL, "succeeded\n" );

	QGL_LOG_EXT_ENTRIES( QGL_EXTRA_NULL_GL, QGL_EXTRA_NULL_WGL )

#define QGL_CORE_GL( n )    QGL_BIND_GL( n );
#define QGL_CORE_WGL( n )   QGL_BIND_WGL( n );
#include "../renderer/qgl_entries.h"

	QGL_LOG_TAIL_ENTRIES( QGL_EXTRA_NULL_GL, QGL_EXTRA_NULL_WGL )

	/* check logging */
	{
		int logFile = r_logFile->integer;

		QGL_EnableErrorChecking( ( !logFile && r_debugGLErrors->integer ) ? qtrue : qfalse );
		QGL_EnableLogging( logFile );
	}

	return qtrue;
}

/*
===========================================================================

glGetError / GetLastError wrappers.  QGL_EnableErrorChecking points every
non-NULL qgl pointer at the matching wrapper below.
Each one calls the driver, then reads the error state and prints it: GL
entry points through dllGetError, WGL ones through GetLastError.

===========================================================================
*/

#define QGL_CHECK_GL( name ) \
	do { \
		GLenum err_ = dllGetError(); \
		if ( err_ ) { \
			Com_Printf( "^3" name ": glGetError() = 0x%04x\n", err_ ); \
		} \
	} while ( 0 )

#define QGL_CHECK_WGL( name ) \
	do { \
		DWORD err_ = GetLastError(); \
		if ( err_ ) { \
			Com_Printf( "^3" name ": GetLastError() = 0x%04x\n", err_ ); \
		} \
	} while ( 0 )

static void QGLAPI qglCheckedAccum( GLenum op, GLfloat value ) {
	dllAccum( op, value );
	QGL_CHECK_GL( "glAccum" );
}

static void QGLAPI qglCheckedAlphaFunc( GLenum func, GLclampf ref ) {
	dllAlphaFunc( func, ref );
	QGL_CHECK_GL( "glAlphaFunc" );
}

static GLboolean QGLAPI qglCheckedAreTexturesResident( GLsizei n, const GLuint *textures, GLboolean *residences ) {
	GLboolean result = dllAreTexturesResident( n, textures, residences );
	QGL_CHECK_GL( "glAreTexturesResident" );
	return result;
}

static void QGLAPI qglCheckedArrayElement( GLint i ) {
	dllArrayElement( i );
	QGL_CHECK_GL( "glArrayElement" );
}

static void QGLAPI qglCheckedBegin( GLenum mode ) {
	dllBegin( mode );
	QGL_CHECK_GL( "glBegin" );
}

static void QGLAPI qglCheckedBindTexture( GLenum target, GLuint texture ) {
	dllBindTexture( target, texture );
	QGL_CHECK_GL( "glBindTexture" );
}

static void QGLAPI qglCheckedBitmap( GLsizei width, GLsizei height, GLfloat xorig, GLfloat yorig, GLfloat xmove, GLfloat ymove, const GLubyte *bitmap ) {
	dllBitmap( width, height, xorig, yorig, xmove, ymove, bitmap );
	QGL_CHECK_GL( "glBitmap" );
}

static void QGLAPI qglCheckedBlendFunc( GLenum sfactor, GLenum dfactor ) {
	dllBlendFunc( sfactor, dfactor );
	QGL_CHECK_GL( "glBlendFunc" );
}

static void QGLAPI qglCheckedCallList( GLuint list ) {
	dllCallList( list );
	QGL_CHECK_GL( "glCallList" );
}

static void QGLAPI qglCheckedCallLists( GLsizei n, GLenum type, const GLvoid *lists ) {
	dllCallLists( n, type, lists );
	QGL_CHECK_GL( "glCallLists" );
}

static void QGLAPI qglCheckedClear( GLbitfield mask ) {
	dllClear( mask );
	QGL_CHECK_GL( "glClear" );
}

static void QGLAPI qglCheckedClearAccum( GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha ) {
	dllClearAccum( red, green, blue, alpha );
	QGL_CHECK_GL( "glClearAccum" );
}

static void QGLAPI qglCheckedClearColor( GLclampf red, GLclampf green, GLclampf blue, GLclampf alpha ) {
	dllClearColor( red, green, blue, alpha );
	QGL_CHECK_GL( "glClearColor" );
}

static void QGLAPI qglCheckedClearDepth( GLclampd depth ) {
	dllClearDepth( depth );
	QGL_CHECK_GL( "glClearDepth" );
}

static void QGLAPI qglCheckedClearIndex( GLfloat c ) {
	dllClearIndex( c );
	QGL_CHECK_GL( "glClearIndex" );
}

static void QGLAPI qglCheckedClearStencil( GLint s ) {
	dllClearStencil( s );
	QGL_CHECK_GL( "glClearStencil" );
}

static void QGLAPI qglCheckedClipPlane( GLenum plane, const GLdouble *equation ) {
	dllClipPlane( plane, equation );
	QGL_CHECK_GL( "glClipPlane" );
}

static void QGLAPI qglCheckedColor3b( GLbyte red, GLbyte green, GLbyte blue ) {
	dllColor3b( red, green, blue );
	QGL_CHECK_GL( "glColor3b" );
}

static void QGLAPI qglCheckedColor3bv( const GLbyte *v ) {
	dllColor3bv( v );
	QGL_CHECK_GL( "glColor3bv" );
}

static void QGLAPI qglCheckedColor3d( GLdouble red, GLdouble green, GLdouble blue ) {
	dllColor3d( red, green, blue );
	QGL_CHECK_GL( "glColor3d" );
}

static void QGLAPI qglCheckedColor3dv( const GLdouble *v ) {
	dllColor3dv( v );
	QGL_CHECK_GL( "glColor3dv" );
}

static void QGLAPI qglCheckedColor3f( GLfloat red, GLfloat green, GLfloat blue ) {
	dllColor3f( red, green, blue );
	QGL_CHECK_GL( "glColor3f" );
}

static void QGLAPI qglCheckedColor3fv( const GLfloat *v ) {
	dllColor3fv( v );
	QGL_CHECK_GL( "glColor3fv" );
}

static void QGLAPI qglCheckedColor3i( GLint red, GLint green, GLint blue ) {
	dllColor3i( red, green, blue );
	QGL_CHECK_GL( "glColor3i" );
}

static void QGLAPI qglCheckedColor3iv( const GLint *v ) {
	dllColor3iv( v );
	QGL_CHECK_GL( "glColor3iv" );
}

static void QGLAPI qglCheckedColor3s( GLshort red, GLshort green, GLshort blue ) {
	dllColor3s( red, green, blue );
	QGL_CHECK_GL( "glColor3s" );
}

static void QGLAPI qglCheckedColor3sv( const GLshort *v ) {
	dllColor3sv( v );
	QGL_CHECK_GL( "glColor3sv" );
}

static void QGLAPI qglCheckedColor3ub( GLubyte red, GLubyte green, GLubyte blue ) {
	dllColor3ub( red, green, blue );
	QGL_CHECK_GL( "glColor3ub" );
}

static void QGLAPI qglCheckedColor3ubv( const GLubyte *v ) {
	dllColor3ubv( v );
	QGL_CHECK_GL( "glColor3ubv" );
}

static void QGLAPI qglCheckedColor3ui( GLuint red, GLuint green, GLuint blue ) {
	dllColor3ui( red, green, blue );
	QGL_CHECK_GL( "glColor3ui" );
}

static void QGLAPI qglCheckedColor3uiv( const GLuint *v ) {
	dllColor3uiv( v );
	QGL_CHECK_GL( "glColor3uiv" );
}

static void QGLAPI qglCheckedColor3us( GLushort red, GLushort green, GLushort blue ) {
	dllColor3us( red, green, blue );
	QGL_CHECK_GL( "glColor3us" );
}

static void QGLAPI qglCheckedColor3usv( const GLushort *v ) {
	dllColor3usv( v );
	QGL_CHECK_GL( "glColor3usv" );
}

static void QGLAPI qglCheckedColor4b( GLbyte red, GLbyte green, GLbyte blue, GLbyte alpha ) {
	dllColor4b( red, green, blue, alpha );
	QGL_CHECK_GL( "glColor4b" );
}

static void QGLAPI qglCheckedColor4bv( const GLbyte *v ) {
	dllColor4bv( v );
	QGL_CHECK_GL( "glColor4bv" );
}

static void QGLAPI qglCheckedColor4d( GLdouble red, GLdouble green, GLdouble blue, GLdouble alpha ) {
	dllColor4d( red, green, blue, alpha );
	QGL_CHECK_GL( "glColor4d" );
}

static void QGLAPI qglCheckedColor4dv( const GLdouble *v ) {
	dllColor4dv( v );
	QGL_CHECK_GL( "glColor4dv" );
}

static void QGLAPI qglCheckedColor4f( GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha ) {
	dllColor4f( red, green, blue, alpha );
	QGL_CHECK_GL( "glColor4f" );
}

static void QGLAPI qglCheckedColor4fv( const GLfloat *v ) {
	dllColor4fv( v );
	QGL_CHECK_GL( "glColor4fv" );
}

static void QGLAPI qglCheckedColor4i( GLint red, GLint green, GLint blue, GLint alpha ) {
	dllColor4i( red, green, blue, alpha );
	QGL_CHECK_GL( "glColor4i" );
}

static void QGLAPI qglCheckedColor4iv( const GLint *v ) {
	dllColor4iv( v );
	QGL_CHECK_GL( "glColor4iv" );
}

static void QGLAPI qglCheckedColor4s( GLshort red, GLshort green, GLshort blue, GLshort alpha ) {
	dllColor4s( red, green, blue, alpha );
	QGL_CHECK_GL( "glColor4s" );
}

static void QGLAPI qglCheckedColor4sv( const GLshort *v ) {
	dllColor4sv( v );
	QGL_CHECK_GL( "glColor4sv" );
}

static void QGLAPI qglCheckedColor4ub( GLubyte red, GLubyte green, GLubyte blue, GLubyte alpha ) {
	dllColor4ub( red, green, blue, alpha );
	QGL_CHECK_GL( "glColor4ub" );
}

static void QGLAPI qglCheckedColor4ubv( const GLubyte *v ) {
	dllColor4ubv( v );
	QGL_CHECK_GL( "glColor4ubv" );
}

static void QGLAPI qglCheckedColor4ui( GLuint red, GLuint green, GLuint blue, GLuint alpha ) {
	dllColor4ui( red, green, blue, alpha );
	QGL_CHECK_GL( "glColor4ui" );
}

static void QGLAPI qglCheckedColor4uiv( const GLuint *v ) {
	dllColor4uiv( v );
	QGL_CHECK_GL( "glColor4uiv" );
}

static void QGLAPI qglCheckedColor4us( GLushort red, GLushort green, GLushort blue, GLushort alpha ) {
	dllColor4us( red, green, blue, alpha );
	QGL_CHECK_GL( "glColor4us" );
}

static void QGLAPI qglCheckedColor4usv( const GLushort *v ) {
	dllColor4usv( v );
	QGL_CHECK_GL( "glColor4usv" );
}

static void QGLAPI qglCheckedColorMask( GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha ) {
	dllColorMask( red, green, blue, alpha );
	QGL_CHECK_GL( "glColorMask" );
}

static void QGLAPI qglCheckedColorMaterial( GLenum face, GLenum mode ) {
	dllColorMaterial( face, mode );
	QGL_CHECK_GL( "glColorMaterial" );
}

static void QGLAPI qglCheckedColorPointer( GLint size, GLenum type, GLsizei stride, const GLvoid *pointer ) {
	dllColorPointer( size, type, stride, pointer );
	QGL_CHECK_GL( "glColorPointer" );
}

static void QGLAPI qglCheckedCopyPixels( GLint x, GLint y, GLsizei width, GLsizei height, GLenum type ) {
	dllCopyPixels( x, y, width, height, type );
	QGL_CHECK_GL( "glCopyPixels" );
}

static void QGLAPI qglCheckedCopyTexImage1D( GLenum target, GLint level, GLenum internalFormat, GLint x, GLint y, GLsizei width, GLint border ) {
	dllCopyTexImage1D( target, level, internalFormat, x, y, width, border );
	QGL_CHECK_GL( "glCopyTexImage1D" );
}

static void QGLAPI qglCheckedCopyTexImage2D( GLenum target, GLint level, GLenum internalFormat, GLint x, GLint y, GLsizei width, GLsizei height, GLint border ) {
	dllCopyTexImage2D( target, level, internalFormat, x, y, width, height, border );
	QGL_CHECK_GL( "glCopyTexImage2D" );
}

static void QGLAPI qglCheckedCopyTexSubImage1D( GLenum target, GLint level, GLint xoffset, GLint x, GLint y, GLsizei width ) {
	dllCopyTexSubImage1D( target, level, xoffset, x, y, width );
	QGL_CHECK_GL( "glCopyTexSubImage1D" );
}

static void QGLAPI qglCheckedCopyTexSubImage2D( GLenum target, GLint level, GLint xoffset, GLint yoffset, GLint x, GLint y, GLsizei width, GLsizei height ) {
	dllCopyTexSubImage2D( target, level, xoffset, yoffset, x, y, width, height );
	QGL_CHECK_GL( "glCopyTexSubImage2D" );
}

static void QGLAPI qglCheckedCullFace( GLenum mode ) {
	dllCullFace( mode );
	QGL_CHECK_GL( "glCullFace" );
}

static void QGLAPI qglCheckedDeleteLists( GLuint list, GLsizei range ) {
	dllDeleteLists( list, range );
	QGL_CHECK_GL( "glDeleteLists" );
}

static void QGLAPI qglCheckedDeleteTextures( GLsizei n, const GLuint *textures ) {
	dllDeleteTextures( n, textures );
	QGL_CHECK_GL( "glDeleteTextures" );
}

static void QGLAPI qglCheckedDepthFunc( GLenum func ) {
	dllDepthFunc( func );
	QGL_CHECK_GL( "glDepthFunc" );
}

static void QGLAPI qglCheckedDepthMask( GLboolean flag ) {
	dllDepthMask( flag );
	QGL_CHECK_GL( "glDepthMask" );
}

static void QGLAPI qglCheckedDepthRange( GLclampd zNear, GLclampd zFar ) {
	dllDepthRange( zNear, zFar );
	QGL_CHECK_GL( "glDepthRange" );
}

static void QGLAPI qglCheckedDisable( GLenum cap ) {
	dllDisable( cap );
	QGL_CHECK_GL( "glDisable" );
}

static void QGLAPI qglCheckedDisableClientState( GLenum array ) {
	dllDisableClientState( array );
	QGL_CHECK_GL( "glDisableClientState" );
}

static void QGLAPI qglCheckedDrawArrays( GLenum mode, GLint first, GLsizei count ) {
	dllDrawArrays( mode, first, count );
	QGL_CHECK_GL( "glDrawArrays" );
}

static void QGLAPI qglCheckedDrawBuffer( GLenum mode ) {
	dllDrawBuffer( mode );
	QGL_CHECK_GL( "glDrawBuffer" );
}

static void QGLAPI qglCheckedDrawElements( GLenum mode, GLsizei count, GLenum type, const GLvoid *indices ) {
	dllDrawElements( mode, count, type, indices );
	QGL_CHECK_GL( "glDrawElements" );
}

static void QGLAPI qglCheckedDrawPixels( GLsizei width, GLsizei height, GLenum format, GLenum type, const GLvoid *pixels ) {
	dllDrawPixels( width, height, format, type, pixels );
	QGL_CHECK_GL( "glDrawPixels" );
}

static void QGLAPI qglCheckedEdgeFlag( GLboolean flag ) {
	dllEdgeFlag( flag );
	QGL_CHECK_GL( "glEdgeFlag" );
}

static void QGLAPI qglCheckedEdgeFlagPointer( GLsizei stride, const GLvoid *pointer ) {
	dllEdgeFlagPointer( stride, pointer );
	QGL_CHECK_GL( "glEdgeFlagPointer" );
}

static void QGLAPI qglCheckedEdgeFlagv( const GLboolean *flag ) {
	dllEdgeFlagv( flag );
	QGL_CHECK_GL( "glEdgeFlagv" );
}

static void QGLAPI qglCheckedEnable( GLenum cap ) {
	dllEnable( cap );
	QGL_CHECK_GL( "glEnable" );
}

static void QGLAPI qglCheckedEnableClientState( GLenum array ) {
	dllEnableClientState( array );
	QGL_CHECK_GL( "glEnableClientState" );
}

static void QGLAPI qglCheckedEnd( void ) {
	dllEnd();
	QGL_CHECK_GL( "glEnd" );
}

static void QGLAPI qglCheckedEndList( void ) {
	dllEndList();
	QGL_CHECK_GL( "glEndList" );
}

static void QGLAPI qglCheckedEvalCoord1d( GLdouble u ) {
	dllEvalCoord1d( u );
	QGL_CHECK_GL( "glEvalCoord1d" );
}

static void QGLAPI qglCheckedEvalCoord1dv( const GLdouble *u ) {
	dllEvalCoord1dv( u );
	QGL_CHECK_GL( "glEvalCoord1dv" );
}

static void QGLAPI qglCheckedEvalCoord1f( GLfloat u ) {
	dllEvalCoord1f( u );
	QGL_CHECK_GL( "glEvalCoord1f" );
}

static void QGLAPI qglCheckedEvalCoord1fv( const GLfloat *u ) {
	dllEvalCoord1fv( u );
	QGL_CHECK_GL( "glEvalCoord1fv" );
}

static void QGLAPI qglCheckedEvalCoord2d( GLdouble u, GLdouble v ) {
	dllEvalCoord2d( u, v );
	QGL_CHECK_GL( "glEvalCoord2d" );
}

static void QGLAPI qglCheckedEvalCoord2dv( const GLdouble *u ) {
	dllEvalCoord2dv( u );
	QGL_CHECK_GL( "glEvalCoord2dv" );
}

static void QGLAPI qglCheckedEvalCoord2f( GLfloat u, GLfloat v ) {
	dllEvalCoord2f( u, v );
	QGL_CHECK_GL( "glEvalCoord2f" );
}

static void QGLAPI qglCheckedEvalCoord2fv( const GLfloat *u ) {
	dllEvalCoord2fv( u );
	QGL_CHECK_GL( "glEvalCoord2fv" );
}

static void QGLAPI qglCheckedEvalMesh1( GLenum mode, GLint i1, GLint i2 ) {
	dllEvalMesh1( mode, i1, i2 );
	QGL_CHECK_GL( "glEvalMesh1" );
}

static void QGLAPI qglCheckedEvalMesh2( GLenum mode, GLint i1, GLint i2, GLint j1, GLint j2 ) {
	dllEvalMesh2( mode, i1, i2, j1, j2 );
	QGL_CHECK_GL( "glEvalMesh2" );
}

static void QGLAPI qglCheckedEvalPoint1( GLint i ) {
	dllEvalPoint1( i );
	QGL_CHECK_GL( "glEvalPoint1" );
}

static void QGLAPI qglCheckedEvalPoint2( GLint i, GLint j ) {
	dllEvalPoint2( i, j );
	QGL_CHECK_GL( "glEvalPoint2" );
}

static void QGLAPI qglCheckedFeedbackBuffer( GLsizei size, GLenum type, GLfloat *buffer ) {
	dllFeedbackBuffer( size, type, buffer );
	QGL_CHECK_GL( "glFeedbackBuffer" );
}

static void QGLAPI qglCheckedFinish( void ) {
	dllFinish();
	QGL_CHECK_GL( "glFinish" );
}

static void QGLAPI qglCheckedFlush( void ) {
	dllFlush();
	QGL_CHECK_GL( "glFlush" );
}

static void QGLAPI qglCheckedFogf( GLenum pname, GLfloat param ) {
	dllFogf( pname, param );
	QGL_CHECK_GL( "glFogf" );
}

static void QGLAPI qglCheckedFogfv( GLenum pname, const GLfloat *params ) {
	dllFogfv( pname, params );
	QGL_CHECK_GL( "glFogfv" );
}

static void QGLAPI qglCheckedFogi( GLenum pname, GLint param ) {
	dllFogi( pname, param );
	QGL_CHECK_GL( "glFogi" );
}

static void QGLAPI qglCheckedFogiv( GLenum pname, const GLint *params ) {
	dllFogiv( pname, params );
	QGL_CHECK_GL( "glFogiv" );
}

static void QGLAPI qglCheckedFrontFace( GLenum mode ) {
	dllFrontFace( mode );
	QGL_CHECK_GL( "glFrontFace" );
}

static void QGLAPI qglCheckedFrustum( GLdouble left, GLdouble right, GLdouble bottom, GLdouble top, GLdouble zNear, GLdouble zFar ) {
	dllFrustum( left, right, bottom, top, zNear, zFar );
	QGL_CHECK_GL( "glFrustum" );
}

static GLuint QGLAPI qglCheckedGenLists( GLsizei range ) {
	GLuint result = dllGenLists( range );
	QGL_CHECK_GL( "glGenLists" );
	return result;
}

static void QGLAPI qglCheckedGenTextures( GLsizei n, GLuint *textures ) {
	dllGenTextures( n, textures );
	QGL_CHECK_GL( "glGenTextures" );
}

static void QGLAPI qglCheckedGetBooleanv( GLenum pname, GLboolean *params ) {
	dllGetBooleanv( pname, params );
	QGL_CHECK_GL( "glGetBooleanv" );
}

static void QGLAPI qglCheckedGetClipPlane( GLenum plane, GLdouble *equation ) {
	dllGetClipPlane( plane, equation );
	QGL_CHECK_GL( "glGetClipPlane" );
}

static void QGLAPI qglCheckedGetDoublev( GLenum pname, GLdouble *params ) {
	dllGetDoublev( pname, params );
	QGL_CHECK_GL( "glGetDoublev" );
}

static GLenum QGLAPI qglCheckedGetError( void ) {
	GLenum result = dllGetError();
	QGL_CHECK_GL( "glGetError" );
	return result;
}

static void QGLAPI qglCheckedGetFloatv( GLenum pname, GLfloat *params ) {
	dllGetFloatv( pname, params );
	QGL_CHECK_GL( "glGetFloatv" );
}

static void QGLAPI qglCheckedGetIntegerv( GLenum pname, GLint *params ) {
	dllGetIntegerv( pname, params );
	QGL_CHECK_GL( "glGetIntegerv" );
}

static void QGLAPI qglCheckedGetLightfv( GLenum light, GLenum pname, GLfloat *params ) {
	dllGetLightfv( light, pname, params );
	QGL_CHECK_GL( "glGetLightfv" );
}

static void QGLAPI qglCheckedGetLightiv( GLenum light, GLenum pname, GLint *params ) {
	dllGetLightiv( light, pname, params );
	QGL_CHECK_GL( "glGetLightiv" );
}

static void QGLAPI qglCheckedGetMapdv( GLenum target, GLenum query, GLdouble *v ) {
	dllGetMapdv( target, query, v );
	QGL_CHECK_GL( "glGetMapdv" );
}

static void QGLAPI qglCheckedGetMapfv( GLenum target, GLenum query, GLfloat *v ) {
	dllGetMapfv( target, query, v );
	QGL_CHECK_GL( "glGetMapfv" );
}

static void QGLAPI qglCheckedGetMapiv( GLenum target, GLenum query, GLint *v ) {
	dllGetMapiv( target, query, v );
	QGL_CHECK_GL( "glGetMapiv" );
}

static void QGLAPI qglCheckedGetMaterialfv( GLenum face, GLenum pname, GLfloat *params ) {
	dllGetMaterialfv( face, pname, params );
	QGL_CHECK_GL( "glGetMaterialfv" );
}

static void QGLAPI qglCheckedGetMaterialiv( GLenum face, GLenum pname, GLint *params ) {
	dllGetMaterialiv( face, pname, params );
	QGL_CHECK_GL( "glGetMaterialiv" );
}

static void QGLAPI qglCheckedGetPixelMapfv( GLenum map, GLfloat *values ) {
	dllGetPixelMapfv( map, values );
	QGL_CHECK_GL( "glGetPixelMapfv" );
}

static void QGLAPI qglCheckedGetPixelMapuiv( GLenum map, GLuint *values ) {
	dllGetPixelMapuiv( map, values );
	QGL_CHECK_GL( "glGetPixelMapuiv" );
}

static void QGLAPI qglCheckedGetPixelMapusv( GLenum map, GLushort *values ) {
	dllGetPixelMapusv( map, values );
	QGL_CHECK_GL( "glGetPixelMapusv" );
}

static void QGLAPI qglCheckedGetPointerv( GLenum pname, GLvoid* *params ) {
	dllGetPointerv( pname, params );
	QGL_CHECK_GL( "glGetPointerv" );
}

static void QGLAPI qglCheckedGetPolygonStipple( GLubyte *mask ) {
	dllGetPolygonStipple( mask );
	QGL_CHECK_GL( "glGetPolygonStipple" );
}

static const GLubyte *QGLAPI qglCheckedGetString( GLenum name ) {
	const GLubyte *result = dllGetString( name );
	QGL_CHECK_GL( "glGetString" );
	return result;
}

static void QGLAPI qglCheckedGetTexEnvfv( GLenum target, GLenum pname, GLfloat *params ) {
	dllGetTexEnvfv( target, pname, params );
	QGL_CHECK_GL( "glGetTexEnvfv" );
}

static void QGLAPI qglCheckedGetTexEnviv( GLenum target, GLenum pname, GLint *params ) {
	dllGetTexEnviv( target, pname, params );
	QGL_CHECK_GL( "glGetTexEnviv" );
}

static void QGLAPI qglCheckedGetTexGendv( GLenum coord, GLenum pname, GLdouble *params ) {
	dllGetTexGendv( coord, pname, params );
	QGL_CHECK_GL( "glGetTexGendv" );
}

static void QGLAPI qglCheckedGetTexGenfv( GLenum coord, GLenum pname, GLfloat *params ) {
	dllGetTexGenfv( coord, pname, params );
	QGL_CHECK_GL( "glGetTexGenfv" );
}

static void QGLAPI qglCheckedGetTexGeniv( GLenum coord, GLenum pname, GLint *params ) {
	dllGetTexGeniv( coord, pname, params );
	QGL_CHECK_GL( "glGetTexGeniv" );
}

static void QGLAPI qglCheckedGetTexImage( GLenum target, GLint level, GLenum format, GLenum type, GLvoid *pixels ) {
	dllGetTexImage( target, level, format, type, pixels );
	QGL_CHECK_GL( "glGetTexImage" );
}

static void QGLAPI qglCheckedGetTexLevelParameterfv( GLenum target, GLint level, GLenum pname, GLfloat *params ) {
	dllGetTexLevelParameterfv( target, level, pname, params );
	QGL_CHECK_GL( "glGetTexLevelParameterfv" );
}

static void QGLAPI qglCheckedGetTexLevelParameteriv( GLenum target, GLint level, GLenum pname, GLint *params ) {
	dllGetTexLevelParameteriv( target, level, pname, params );
	QGL_CHECK_GL( "glGetTexLevelParameteriv" );
}

static void QGLAPI qglCheckedGetTexParameterfv( GLenum target, GLenum pname, GLfloat *params ) {
	dllGetTexParameterfv( target, pname, params );
	QGL_CHECK_GL( "glGetTexParameterfv" );
}

static void QGLAPI qglCheckedGetTexParameteriv( GLenum target, GLenum pname, GLint *params ) {
	dllGetTexParameteriv( target, pname, params );
	QGL_CHECK_GL( "glGetTexParameteriv" );
}

static void QGLAPI qglCheckedHint( GLenum target, GLenum mode ) {
	dllHint( target, mode );
	QGL_CHECK_GL( "glHint" );
}

static void QGLAPI qglCheckedIndexMask( GLuint mask ) {
	dllIndexMask( mask );
	QGL_CHECK_GL( "glIndexMask" );
}

static void QGLAPI qglCheckedIndexPointer( GLenum type, GLsizei stride, const GLvoid *pointer ) {
	dllIndexPointer( type, stride, pointer );
	QGL_CHECK_GL( "glIndexPointer" );
}

static void QGLAPI qglCheckedIndexd( GLdouble c ) {
	dllIndexd( c );
	QGL_CHECK_GL( "glIndexd" );
}

static void QGLAPI qglCheckedIndexdv( const GLdouble *c ) {
	dllIndexdv( c );
	QGL_CHECK_GL( "glIndexdv" );
}

static void QGLAPI qglCheckedIndexf( GLfloat c ) {
	dllIndexf( c );
	QGL_CHECK_GL( "glIndexf" );
}

static void QGLAPI qglCheckedIndexfv( const GLfloat *c ) {
	dllIndexfv( c );
	QGL_CHECK_GL( "glIndexfv" );
}

static void QGLAPI qglCheckedIndexi( GLint c ) {
	dllIndexi( c );
	QGL_CHECK_GL( "glIndexi" );
}

static void QGLAPI qglCheckedIndexiv( const GLint *c ) {
	dllIndexiv( c );
	QGL_CHECK_GL( "glIndexiv" );
}

static void QGLAPI qglCheckedIndexs( GLshort c ) {
	dllIndexs( c );
	QGL_CHECK_GL( "glIndexs" );
}

static void QGLAPI qglCheckedIndexsv( const GLshort *c ) {
	dllIndexsv( c );
	QGL_CHECK_GL( "glIndexsv" );
}

static void QGLAPI qglCheckedIndexub( GLubyte c ) {
	dllIndexub( c );
	QGL_CHECK_GL( "glIndexub" );
}

static void QGLAPI qglCheckedIndexubv( const GLubyte *c ) {
	dllIndexubv( c );
	QGL_CHECK_GL( "glIndexubv" );
}

static void QGLAPI qglCheckedInitNames( void ) {
	dllInitNames();
	QGL_CHECK_GL( "glInitNames" );
}

static void QGLAPI qglCheckedInterleavedArrays( GLenum format, GLsizei stride, const GLvoid *pointer ) {
	dllInterleavedArrays( format, stride, pointer );
	QGL_CHECK_GL( "glInterleavedArrays" );
}

static GLboolean QGLAPI qglCheckedIsEnabled( GLenum cap ) {
	GLboolean result = dllIsEnabled( cap );
	QGL_CHECK_GL( "glIsEnabled" );
	return result;
}

static GLboolean QGLAPI qglCheckedIsList( GLuint list ) {
	GLboolean result = dllIsList( list );
	QGL_CHECK_GL( "glIsList" );
	return result;
}

static GLboolean QGLAPI qglCheckedIsTexture( GLuint texture ) {
	GLboolean result = dllIsTexture( texture );
	QGL_CHECK_GL( "glIsTexture" );
	return result;
}

static void QGLAPI qglCheckedLightModelf( GLenum pname, GLfloat param ) {
	dllLightModelf( pname, param );
	QGL_CHECK_GL( "glLightModelf" );
}

static void QGLAPI qglCheckedLightModelfv( GLenum pname, const GLfloat *params ) {
	dllLightModelfv( pname, params );
	QGL_CHECK_GL( "glLightModelfv" );
}

static void QGLAPI qglCheckedLightModeli( GLenum pname, GLint param ) {
	dllLightModeli( pname, param );
	QGL_CHECK_GL( "glLightModeli" );
}

static void QGLAPI qglCheckedLightModeliv( GLenum pname, const GLint *params ) {
	dllLightModeliv( pname, params );
	QGL_CHECK_GL( "glLightModeliv" );
}

static void QGLAPI qglCheckedLightf( GLenum light, GLenum pname, GLfloat param ) {
	dllLightf( light, pname, param );
	QGL_CHECK_GL( "glLightf" );
}

static void QGLAPI qglCheckedLightfv( GLenum light, GLenum pname, const GLfloat *params ) {
	dllLightfv( light, pname, params );
	QGL_CHECK_GL( "glLightfv" );
}

static void QGLAPI qglCheckedLighti( GLenum light, GLenum pname, GLint param ) {
	dllLighti( light, pname, param );
	QGL_CHECK_GL( "glLighti" );
}

static void QGLAPI qglCheckedLightiv( GLenum light, GLenum pname, const GLint *params ) {
	dllLightiv( light, pname, params );
	QGL_CHECK_GL( "glLightiv" );
}

static void QGLAPI qglCheckedLineStipple( GLint factor, GLushort pattern ) {
	dllLineStipple( factor, pattern );
	QGL_CHECK_GL( "glLineStipple" );
}

static void QGLAPI qglCheckedLineWidth( GLfloat width ) {
	dllLineWidth( width );
	QGL_CHECK_GL( "glLineWidth" );
}

static void QGLAPI qglCheckedListBase( GLuint base ) {
	dllListBase( base );
	QGL_CHECK_GL( "glListBase" );
}

static void QGLAPI qglCheckedLoadIdentity( void ) {
	dllLoadIdentity();
	QGL_CHECK_GL( "glLoadIdentity" );
}

static void QGLAPI qglCheckedLoadMatrixd( const GLdouble *m ) {
	dllLoadMatrixd( m );
	QGL_CHECK_GL( "glLoadMatrixd" );
}

static void QGLAPI qglCheckedLoadMatrixf( const GLfloat *m ) {
	dllLoadMatrixf( m );
	QGL_CHECK_GL( "glLoadMatrixf" );
}

static void QGLAPI qglCheckedLoadName( GLuint name ) {
	dllLoadName( name );
	QGL_CHECK_GL( "glLoadName" );
}

static void QGLAPI qglCheckedLogicOp( GLenum opcode ) {
	dllLogicOp( opcode );
	QGL_CHECK_GL( "glLogicOp" );
}

static void QGLAPI qglCheckedMap1d( GLenum target, GLdouble u1, GLdouble u2, GLint stride, GLint order, const GLdouble *points ) {
	dllMap1d( target, u1, u2, stride, order, points );
	QGL_CHECK_GL( "glMap1d" );
}

static void QGLAPI qglCheckedMap1f( GLenum target, GLfloat u1, GLfloat u2, GLint stride, GLint order, const GLfloat *points ) {
	dllMap1f( target, u1, u2, stride, order, points );
	QGL_CHECK_GL( "glMap1f" );
}

static void QGLAPI qglCheckedMap2d( GLenum target, GLdouble u1, GLdouble u2, GLint ustride, GLint uorder, GLdouble v1, GLdouble v2, GLint vstride, GLint vorder, const GLdouble *points ) {
	dllMap2d( target, u1, u2, ustride, uorder, v1, v2, vstride, vorder, points );
	QGL_CHECK_GL( "glMap2d" );
}

static void QGLAPI qglCheckedMap2f( GLenum target, GLfloat u1, GLfloat u2, GLint ustride, GLint uorder, GLfloat v1, GLfloat v2, GLint vstride, GLint vorder, const GLfloat *points ) {
	dllMap2f( target, u1, u2, ustride, uorder, v1, v2, vstride, vorder, points );
	QGL_CHECK_GL( "glMap2f" );
}

static void QGLAPI qglCheckedMapGrid1d( GLint un, GLdouble u1, GLdouble u2 ) {
	dllMapGrid1d( un, u1, u2 );
	QGL_CHECK_GL( "glMapGrid1d" );
}

static void QGLAPI qglCheckedMapGrid1f( GLint un, GLfloat u1, GLfloat u2 ) {
	dllMapGrid1f( un, u1, u2 );
	QGL_CHECK_GL( "glMapGrid1f" );
}

static void QGLAPI qglCheckedMapGrid2d( GLint un, GLdouble u1, GLdouble u2, GLint vn, GLdouble v1, GLdouble v2 ) {
	dllMapGrid2d( un, u1, u2, vn, v1, v2 );
	QGL_CHECK_GL( "glMapGrid2d" );
}

static void QGLAPI qglCheckedMapGrid2f( GLint un, GLfloat u1, GLfloat u2, GLint vn, GLfloat v1, GLfloat v2 ) {
	dllMapGrid2f( un, u1, u2, vn, v1, v2 );
	QGL_CHECK_GL( "glMapGrid2f" );
}

static void QGLAPI qglCheckedMaterialf( GLenum face, GLenum pname, GLfloat param ) {
	dllMaterialf( face, pname, param );
	QGL_CHECK_GL( "glMaterialf" );
}

static void QGLAPI qglCheckedMaterialfv( GLenum face, GLenum pname, const GLfloat *params ) {
	dllMaterialfv( face, pname, params );
	QGL_CHECK_GL( "glMaterialfv" );
}

static void QGLAPI qglCheckedMateriali( GLenum face, GLenum pname, GLint param ) {
	dllMateriali( face, pname, param );
	QGL_CHECK_GL( "glMateriali" );
}

static void QGLAPI qglCheckedMaterialiv( GLenum face, GLenum pname, const GLint *params ) {
	dllMaterialiv( face, pname, params );
	QGL_CHECK_GL( "glMaterialiv" );
}

static void QGLAPI qglCheckedMatrixMode( GLenum mode ) {
	dllMatrixMode( mode );
	QGL_CHECK_GL( "glMatrixMode" );
}

static void QGLAPI qglCheckedMultMatrixd( const GLdouble *m ) {
	dllMultMatrixd( m );
	QGL_CHECK_GL( "glMultMatrixd" );
}

static void QGLAPI qglCheckedMultMatrixf( const GLfloat *m ) {
	dllMultMatrixf( m );
	QGL_CHECK_GL( "glMultMatrixf" );
}

static void QGLAPI qglCheckedNewList( GLuint list, GLenum mode ) {
	dllNewList( list, mode );
	QGL_CHECK_GL( "glNewList" );
}

static void QGLAPI qglCheckedNormal3b( GLbyte nx, GLbyte ny, GLbyte nz ) {
	dllNormal3b( nx, ny, nz );
	QGL_CHECK_GL( "glNormal3b" );
}

static void QGLAPI qglCheckedNormal3bv( const GLbyte *v ) {
	dllNormal3bv( v );
	QGL_CHECK_GL( "glNormal3bv" );
}

static void QGLAPI qglCheckedNormal3d( GLdouble nx, GLdouble ny, GLdouble nz ) {
	dllNormal3d( nx, ny, nz );
	QGL_CHECK_GL( "glNormal3d" );
}

static void QGLAPI qglCheckedNormal3dv( const GLdouble *v ) {
	dllNormal3dv( v );
	QGL_CHECK_GL( "glNormal3dv" );
}

static void QGLAPI qglCheckedNormal3f( GLfloat nx, GLfloat ny, GLfloat nz ) {
	dllNormal3f( nx, ny, nz );
	QGL_CHECK_GL( "glNormal3f" );
}

static void QGLAPI qglCheckedNormal3fv( const GLfloat *v ) {
	dllNormal3fv( v );
	QGL_CHECK_GL( "glNormal3fv" );
}

static void QGLAPI qglCheckedNormal3i( GLint nx, GLint ny, GLint nz ) {
	dllNormal3i( nx, ny, nz );
	QGL_CHECK_GL( "glNormal3i" );
}

static void QGLAPI qglCheckedNormal3iv( const GLint *v ) {
	dllNormal3iv( v );
	QGL_CHECK_GL( "glNormal3iv" );
}

static void QGLAPI qglCheckedNormal3s( GLshort nx, GLshort ny, GLshort nz ) {
	dllNormal3s( nx, ny, nz );
	QGL_CHECK_GL( "glNormal3s" );
}

static void QGLAPI qglCheckedNormal3sv( const GLshort *v ) {
	dllNormal3sv( v );
	QGL_CHECK_GL( "glNormal3sv" );
}

static void QGLAPI qglCheckedNormalPointer( GLenum type, GLsizei stride, const GLvoid *pointer ) {
	dllNormalPointer( type, stride, pointer );
	QGL_CHECK_GL( "glNormalPointer" );
}

static void QGLAPI qglCheckedOrtho( GLdouble left, GLdouble right, GLdouble bottom, GLdouble top, GLdouble zNear, GLdouble zFar ) {
	dllOrtho( left, right, bottom, top, zNear, zFar );
	QGL_CHECK_GL( "glOrtho" );
}

static void QGLAPI qglCheckedPassThrough( GLfloat token ) {
	dllPassThrough( token );
	QGL_CHECK_GL( "glPassThrough" );
}

static void QGLAPI qglCheckedPixelMapfv( GLenum map, GLsizei mapsize, const GLfloat *values ) {
	dllPixelMapfv( map, mapsize, values );
	QGL_CHECK_GL( "glPixelMapfv" );
}

static void QGLAPI qglCheckedPixelMapuiv( GLenum map, GLsizei mapsize, const GLuint *values ) {
	dllPixelMapuiv( map, mapsize, values );
	QGL_CHECK_GL( "glPixelMapuiv" );
}

static void QGLAPI qglCheckedPixelMapusv( GLenum map, GLsizei mapsize, const GLushort *values ) {
	dllPixelMapusv( map, mapsize, values );
	QGL_CHECK_GL( "glPixelMapusv" );
}

static void QGLAPI qglCheckedPixelStoref( GLenum pname, GLfloat param ) {
	dllPixelStoref( pname, param );
	QGL_CHECK_GL( "glPixelStoref" );
}

static void QGLAPI qglCheckedPixelStorei( GLenum pname, GLint param ) {
	dllPixelStorei( pname, param );
	QGL_CHECK_GL( "glPixelStorei" );
}

static void QGLAPI qglCheckedPixelTransferf( GLenum pname, GLfloat param ) {
	dllPixelTransferf( pname, param );
	QGL_CHECK_GL( "glPixelTransferf" );
}

static void QGLAPI qglCheckedPixelTransferi( GLenum pname, GLint param ) {
	dllPixelTransferi( pname, param );
	QGL_CHECK_GL( "glPixelTransferi" );
}

static void QGLAPI qglCheckedPixelZoom( GLfloat xfactor, GLfloat yfactor ) {
	dllPixelZoom( xfactor, yfactor );
	QGL_CHECK_GL( "glPixelZoom" );
}

static void QGLAPI qglCheckedPointSize( GLfloat size ) {
	dllPointSize( size );
	QGL_CHECK_GL( "glPointSize" );
}

static void QGLAPI qglCheckedPolygonMode( GLenum face, GLenum mode ) {
	dllPolygonMode( face, mode );
	QGL_CHECK_GL( "glPolygonMode" );
}

static void QGLAPI qglCheckedPolygonOffset( GLfloat factor, GLfloat units ) {
	dllPolygonOffset( factor, units );
	QGL_CHECK_GL( "glPolygonOffset" );
}

static void QGLAPI qglCheckedPolygonStipple( const GLubyte *mask ) {
	dllPolygonStipple( mask );
	QGL_CHECK_GL( "glPolygonStipple" );
}

static void QGLAPI qglCheckedPopAttrib( void ) {
	dllPopAttrib();
	QGL_CHECK_GL( "glPopAttrib" );
}

static void QGLAPI qglCheckedPopClientAttrib( void ) {
	dllPopClientAttrib();
	QGL_CHECK_GL( "glPopClientAttrib" );
}

static void QGLAPI qglCheckedPopMatrix( void ) {
	dllPopMatrix();
	QGL_CHECK_GL( "glPopMatrix" );
}

static void QGLAPI qglCheckedPopName( void ) {
	dllPopName();
	QGL_CHECK_GL( "glPopName" );
}

static void QGLAPI qglCheckedPrioritizeTextures( GLsizei n, const GLuint *textures, const GLclampf *priorities ) {
	dllPrioritizeTextures( n, textures, priorities );
	QGL_CHECK_GL( "glPrioritizeTextures" );
}

static void QGLAPI qglCheckedPushAttrib( GLbitfield mask ) {
	dllPushAttrib( mask );
	QGL_CHECK_GL( "glPushAttrib" );
}

static void QGLAPI qglCheckedPushClientAttrib( GLbitfield mask ) {
	dllPushClientAttrib( mask );
	QGL_CHECK_GL( "glPushClientAttrib" );
}

static void QGLAPI qglCheckedPushMatrix( void ) {
	dllPushMatrix();
	QGL_CHECK_GL( "glPushMatrix" );
}

static void QGLAPI qglCheckedPushName( GLuint name ) {
	dllPushName( name );
	QGL_CHECK_GL( "glPushName" );
}

static void QGLAPI qglCheckedRasterPos2d( GLdouble x, GLdouble y ) {
	dllRasterPos2d( x, y );
	QGL_CHECK_GL( "glRasterPos2d" );
}

static void QGLAPI qglCheckedRasterPos2dv( const GLdouble *v ) {
	dllRasterPos2dv( v );
	QGL_CHECK_GL( "glRasterPos2dv" );
}

static void QGLAPI qglCheckedRasterPos2f( GLfloat x, GLfloat y ) {
	dllRasterPos2f( x, y );
	QGL_CHECK_GL( "glRasterPos2f" );
}

static void QGLAPI qglCheckedRasterPos2fv( const GLfloat *v ) {
	dllRasterPos2fv( v );
	QGL_CHECK_GL( "glRasterPos2fv" );
}

static void QGLAPI qglCheckedRasterPos2i( GLint x, GLint y ) {
	dllRasterPos2i( x, y );
	QGL_CHECK_GL( "glRasterPos2i" );
}

static void QGLAPI qglCheckedRasterPos2iv( const GLint *v ) {
	dllRasterPos2iv( v );
	QGL_CHECK_GL( "glRasterPos2iv" );
}

static void QGLAPI qglCheckedRasterPos2s( GLshort x, GLshort y ) {
	dllRasterPos2s( x, y );
	QGL_CHECK_GL( "glRasterPos2s" );
}

static void QGLAPI qglCheckedRasterPos2sv( const GLshort *v ) {
	dllRasterPos2sv( v );
	QGL_CHECK_GL( "glRasterPos2sv" );
}

static void QGLAPI qglCheckedRasterPos3d( GLdouble x, GLdouble y, GLdouble z ) {
	dllRasterPos3d( x, y, z );
	QGL_CHECK_GL( "glRasterPos3d" );
}

static void QGLAPI qglCheckedRasterPos3dv( const GLdouble *v ) {
	dllRasterPos3dv( v );
	QGL_CHECK_GL( "glRasterPos3dv" );
}

static void QGLAPI qglCheckedRasterPos3f( GLfloat x, GLfloat y, GLfloat z ) {
	dllRasterPos3f( x, y, z );
	QGL_CHECK_GL( "glRasterPos3f" );
}

static void QGLAPI qglCheckedRasterPos3fv( const GLfloat *v ) {
	dllRasterPos3fv( v );
	QGL_CHECK_GL( "glRasterPos3fv" );
}

static void QGLAPI qglCheckedRasterPos3i( GLint x, GLint y, GLint z ) {
	dllRasterPos3i( x, y, z );
	QGL_CHECK_GL( "glRasterPos3i" );
}

static void QGLAPI qglCheckedRasterPos3iv( const GLint *v ) {
	dllRasterPos3iv( v );
	QGL_CHECK_GL( "glRasterPos3iv" );
}

static void QGLAPI qglCheckedRasterPos3s( GLshort x, GLshort y, GLshort z ) {
	dllRasterPos3s( x, y, z );
	QGL_CHECK_GL( "glRasterPos3s" );
}

static void QGLAPI qglCheckedRasterPos3sv( const GLshort *v ) {
	dllRasterPos3sv( v );
	QGL_CHECK_GL( "glRasterPos3sv" );
}

static void QGLAPI qglCheckedRasterPos4d( GLdouble x, GLdouble y, GLdouble z, GLdouble w ) {
	dllRasterPos4d( x, y, z, w );
	QGL_CHECK_GL( "glRasterPos4d" );
}

static void QGLAPI qglCheckedRasterPos4dv( const GLdouble *v ) {
	dllRasterPos4dv( v );
	QGL_CHECK_GL( "glRasterPos4dv" );
}

static void QGLAPI qglCheckedRasterPos4f( GLfloat x, GLfloat y, GLfloat z, GLfloat w ) {
	dllRasterPos4f( x, y, z, w );
	QGL_CHECK_GL( "glRasterPos4f" );
}

static void QGLAPI qglCheckedRasterPos4fv( const GLfloat *v ) {
	dllRasterPos4fv( v );
	QGL_CHECK_GL( "glRasterPos4fv" );
}

static void QGLAPI qglCheckedRasterPos4i( GLint x, GLint y, GLint z, GLint w ) {
	dllRasterPos4i( x, y, z, w );
	QGL_CHECK_GL( "glRasterPos4i" );
}

static void QGLAPI qglCheckedRasterPos4iv( const GLint *v ) {
	dllRasterPos4iv( v );
	QGL_CHECK_GL( "glRasterPos4iv" );
}

static void QGLAPI qglCheckedRasterPos4s( GLshort x, GLshort y, GLshort z, GLshort w ) {
	dllRasterPos4s( x, y, z, w );
	QGL_CHECK_GL( "glRasterPos4s" );
}

static void QGLAPI qglCheckedRasterPos4sv( const GLshort *v ) {
	dllRasterPos4sv( v );
	QGL_CHECK_GL( "glRasterPos4sv" );
}

static void QGLAPI qglCheckedReadBuffer( GLenum mode ) {
	dllReadBuffer( mode );
	QGL_CHECK_GL( "glReadBuffer" );
}

static void QGLAPI qglCheckedReadPixels( GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, GLvoid *pixels ) {
	dllReadPixels( x, y, width, height, format, type, pixels );
	QGL_CHECK_GL( "glReadPixels" );
}

static void QGLAPI qglCheckedRectd( GLdouble x1, GLdouble y1, GLdouble x2, GLdouble y2 ) {
	dllRectd( x1, y1, x2, y2 );
	QGL_CHECK_GL( "glRectd" );
}

static void QGLAPI qglCheckedRectdv( const GLdouble *v1, const GLdouble *v2 ) {
	dllRectdv( v1, v2 );
	QGL_CHECK_GL( "glRectdv" );
}

static void QGLAPI qglCheckedRectf( GLfloat x1, GLfloat y1, GLfloat x2, GLfloat y2 ) {
	dllRectf( x1, y1, x2, y2 );
	QGL_CHECK_GL( "glRectf" );
}

static void QGLAPI qglCheckedRectfv( const GLfloat *v1, const GLfloat *v2 ) {
	dllRectfv( v1, v2 );
	QGL_CHECK_GL( "glRectfv" );
}

static void QGLAPI qglCheckedRecti( GLint x1, GLint y1, GLint x2, GLint y2 ) {
	dllRecti( x1, y1, x2, y2 );
	QGL_CHECK_GL( "glRecti" );
}

static void QGLAPI qglCheckedRectiv( const GLint *v1, const GLint *v2 ) {
	dllRectiv( v1, v2 );
	QGL_CHECK_GL( "glRectiv" );
}

static void QGLAPI qglCheckedRects( GLshort x1, GLshort y1, GLshort x2, GLshort y2 ) {
	dllRects( x1, y1, x2, y2 );
	QGL_CHECK_GL( "glRects" );
}

static void QGLAPI qglCheckedRectsv( const GLshort *v1, const GLshort *v2 ) {
	dllRectsv( v1, v2 );
	QGL_CHECK_GL( "glRectsv" );
}

static GLint QGLAPI qglCheckedRenderMode( GLenum mode ) {
	GLint result = dllRenderMode( mode );
	QGL_CHECK_GL( "glRenderMode" );
	return result;
}

static void QGLAPI qglCheckedRotated( GLdouble angle, GLdouble x, GLdouble y, GLdouble z ) {
	dllRotated( angle, x, y, z );
	QGL_CHECK_GL( "glRotated" );
}

static void QGLAPI qglCheckedRotatef( GLfloat angle, GLfloat x, GLfloat y, GLfloat z ) {
	dllRotatef( angle, x, y, z );
	QGL_CHECK_GL( "glRotatef" );
}

static void QGLAPI qglCheckedScaled( GLdouble x, GLdouble y, GLdouble z ) {
	dllScaled( x, y, z );
	QGL_CHECK_GL( "glScaled" );
}

static void QGLAPI qglCheckedScalef( GLfloat x, GLfloat y, GLfloat z ) {
	dllScalef( x, y, z );
	QGL_CHECK_GL( "glScalef" );
}

static void QGLAPI qglCheckedScissor( GLint x, GLint y, GLsizei width, GLsizei height ) {
	dllScissor( x, y, width, height );
	QGL_CHECK_GL( "glScissor" );
}

static void QGLAPI qglCheckedSelectBuffer( GLsizei size, GLuint *buffer ) {
	dllSelectBuffer( size, buffer );
	QGL_CHECK_GL( "glSelectBuffer" );
}

static void QGLAPI qglCheckedShadeModel( GLenum mode ) {
	dllShadeModel( mode );
	QGL_CHECK_GL( "glShadeModel" );
}

static void QGLAPI qglCheckedStencilFunc( GLenum func, GLint ref, GLuint mask ) {
	dllStencilFunc( func, ref, mask );
	QGL_CHECK_GL( "glStencilFunc" );
}

static void QGLAPI qglCheckedStencilMask( GLuint mask ) {
	dllStencilMask( mask );
	QGL_CHECK_GL( "glStencilMask" );
}

static void QGLAPI qglCheckedStencilOp( GLenum fail, GLenum zfail, GLenum zpass ) {
	dllStencilOp( fail, zfail, zpass );
	QGL_CHECK_GL( "glStencilOp" );
}

static void QGLAPI qglCheckedTexCoord1d( GLdouble s ) {
	dllTexCoord1d( s );
	QGL_CHECK_GL( "glTexCoord1d" );
}

static void QGLAPI qglCheckedTexCoord1dv( const GLdouble *v ) {
	dllTexCoord1dv( v );
	QGL_CHECK_GL( "glTexCoord1dv" );
}

static void QGLAPI qglCheckedTexCoord1f( GLfloat s ) {
	dllTexCoord1f( s );
	QGL_CHECK_GL( "glTexCoord1f" );
}

static void QGLAPI qglCheckedTexCoord1fv( const GLfloat *v ) {
	dllTexCoord1fv( v );
	QGL_CHECK_GL( "glTexCoord1fv" );
}

static void QGLAPI qglCheckedTexCoord1i( GLint s ) {
	dllTexCoord1i( s );
	QGL_CHECK_GL( "glTexCoord1i" );
}

static void QGLAPI qglCheckedTexCoord1iv( const GLint *v ) {
	dllTexCoord1iv( v );
	QGL_CHECK_GL( "glTexCoord1iv" );
}

static void QGLAPI qglCheckedTexCoord1s( GLshort s ) {
	dllTexCoord1s( s );
	QGL_CHECK_GL( "glTexCoord1s" );
}

static void QGLAPI qglCheckedTexCoord1sv( const GLshort *v ) {
	dllTexCoord1sv( v );
	QGL_CHECK_GL( "glTexCoord1sv" );
}

static void QGLAPI qglCheckedTexCoord2d( GLdouble s, GLdouble t ) {
	dllTexCoord2d( s, t );
	QGL_CHECK_GL( "glTexCoord2d" );
}

static void QGLAPI qglCheckedTexCoord2dv( const GLdouble *v ) {
	dllTexCoord2dv( v );
	QGL_CHECK_GL( "glTexCoord2dv" );
}

static void QGLAPI qglCheckedTexCoord2f( GLfloat s, GLfloat t ) {
	dllTexCoord2f( s, t );
	QGL_CHECK_GL( "glTexCoord2f" );
}

static void QGLAPI qglCheckedTexCoord2fv( const GLfloat *v ) {
	dllTexCoord2fv( v );
	QGL_CHECK_GL( "glTexCoord2fv" );
}

static void QGLAPI qglCheckedTexCoord2i( GLint s, GLint t ) {
	dllTexCoord2i( s, t );
	QGL_CHECK_GL( "glTexCoord2i" );
}

static void QGLAPI qglCheckedTexCoord2iv( const GLint *v ) {
	dllTexCoord2iv( v );
	QGL_CHECK_GL( "glTexCoord2iv" );
}

static void QGLAPI qglCheckedTexCoord2s( GLshort s, GLshort t ) {
	dllTexCoord2s( s, t );
	QGL_CHECK_GL( "glTexCoord2s" );
}

static void QGLAPI qglCheckedTexCoord2sv( const GLshort *v ) {
	dllTexCoord2sv( v );
	QGL_CHECK_GL( "glTexCoord2sv" );
}

static void QGLAPI qglCheckedTexCoord3d( GLdouble s, GLdouble t, GLdouble r ) {
	dllTexCoord3d( s, t, r );
	QGL_CHECK_GL( "glTexCoord3d" );
}

static void QGLAPI qglCheckedTexCoord3dv( const GLdouble *v ) {
	dllTexCoord3dv( v );
	QGL_CHECK_GL( "glTexCoord3dv" );
}

static void QGLAPI qglCheckedTexCoord3f( GLfloat s, GLfloat t, GLfloat r ) {
	dllTexCoord3f( s, t, r );
	QGL_CHECK_GL( "glTexCoord3f" );
}

static void QGLAPI qglCheckedTexCoord3fv( const GLfloat *v ) {
	dllTexCoord3fv( v );
	QGL_CHECK_GL( "glTexCoord3fv" );
}

static void QGLAPI qglCheckedTexCoord3i( GLint s, GLint t, GLint r ) {
	dllTexCoord3i( s, t, r );
	QGL_CHECK_GL( "glTexCoord3i" );
}

static void QGLAPI qglCheckedTexCoord3iv( const GLint *v ) {
	dllTexCoord3iv( v );
	QGL_CHECK_GL( "glTexCoord3iv" );
}

static void QGLAPI qglCheckedTexCoord3s( GLshort s, GLshort t, GLshort r ) {
	dllTexCoord3s( s, t, r );
	QGL_CHECK_GL( "glTexCoord3s" );
}

static void QGLAPI qglCheckedTexCoord3sv( const GLshort *v ) {
	dllTexCoord3sv( v );
	QGL_CHECK_GL( "glTexCoord3sv" );
}

static void QGLAPI qglCheckedTexCoord4d( GLdouble s, GLdouble t, GLdouble r, GLdouble q ) {
	dllTexCoord4d( s, t, r, q );
	QGL_CHECK_GL( "glTexCoord4d" );
}

static void QGLAPI qglCheckedTexCoord4dv( const GLdouble *v ) {
	dllTexCoord4dv( v );
	QGL_CHECK_GL( "glTexCoord4dv" );
}

static void QGLAPI qglCheckedTexCoord4f( GLfloat s, GLfloat t, GLfloat r, GLfloat q ) {
	dllTexCoord4f( s, t, r, q );
	QGL_CHECK_GL( "glTexCoord4f" );
}

static void QGLAPI qglCheckedTexCoord4fv( const GLfloat *v ) {
	dllTexCoord4fv( v );
	QGL_CHECK_GL( "glTexCoord4fv" );
}

static void QGLAPI qglCheckedTexCoord4i( GLint s, GLint t, GLint r, GLint q ) {
	dllTexCoord4i( s, t, r, q );
	QGL_CHECK_GL( "glTexCoord4i" );
}

static void QGLAPI qglCheckedTexCoord4iv( const GLint *v ) {
	dllTexCoord4iv( v );
	QGL_CHECK_GL( "glTexCoord4iv" );
}

static void QGLAPI qglCheckedTexCoord4s( GLshort s, GLshort t, GLshort r, GLshort q ) {
	dllTexCoord4s( s, t, r, q );
	QGL_CHECK_GL( "glTexCoord4s" );
}

static void QGLAPI qglCheckedTexCoord4sv( const GLshort *v ) {
	dllTexCoord4sv( v );
	QGL_CHECK_GL( "glTexCoord4sv" );
}

static void QGLAPI qglCheckedTexCoordPointer( GLint size, GLenum type, GLsizei stride, const GLvoid *pointer ) {
	dllTexCoordPointer( size, type, stride, pointer );
	QGL_CHECK_GL( "glTexCoordPointer" );
}

static void QGLAPI qglCheckedTexEnvf( GLenum target, GLenum pname, GLfloat param ) {
	dllTexEnvf( target, pname, param );
	QGL_CHECK_GL( "glTexEnvf" );
}

static void QGLAPI qglCheckedTexEnvfv( GLenum target, GLenum pname, const GLfloat *params ) {
	dllTexEnvfv( target, pname, params );
	QGL_CHECK_GL( "glTexEnvfv" );
}

static void QGLAPI qglCheckedTexEnvi( GLenum target, GLenum pname, GLint param ) {
	dllTexEnvi( target, pname, param );
	QGL_CHECK_GL( "glTexEnvi" );
}

static void QGLAPI qglCheckedTexEnviv( GLenum target, GLenum pname, const GLint *params ) {
	dllTexEnviv( target, pname, params );
	QGL_CHECK_GL( "glTexEnviv" );
}

static void QGLAPI qglCheckedTexGend( GLenum coord, GLenum pname, GLdouble param ) {
	dllTexGend( coord, pname, param );
	QGL_CHECK_GL( "glTexGend" );
}

static void QGLAPI qglCheckedTexGendv( GLenum coord, GLenum pname, const GLdouble *params ) {
	dllTexGendv( coord, pname, params );
	QGL_CHECK_GL( "glTexGendv" );
}

static void QGLAPI qglCheckedTexGenf( GLenum coord, GLenum pname, GLfloat param ) {
	dllTexGenf( coord, pname, param );
	QGL_CHECK_GL( "glTexGenf" );
}

static void QGLAPI qglCheckedTexGenfv( GLenum coord, GLenum pname, const GLfloat *params ) {
	dllTexGenfv( coord, pname, params );
	QGL_CHECK_GL( "glTexGenfv" );
}

static void QGLAPI qglCheckedTexGeni( GLenum coord, GLenum pname, GLint param ) {
	dllTexGeni( coord, pname, param );
	QGL_CHECK_GL( "glTexGeni" );
}

static void QGLAPI qglCheckedTexGeniv( GLenum coord, GLenum pname, const GLint *params ) {
	dllTexGeniv( coord, pname, params );
	QGL_CHECK_GL( "glTexGeniv" );
}

static void QGLAPI qglCheckedTexImage1D( GLenum target, GLint level, GLint internalformat, GLsizei width, GLint border, GLenum format, GLenum type, const GLvoid *pixels ) {
	dllTexImage1D( target, level, internalformat, width, border, format, type, pixels );
	QGL_CHECK_GL( "glTexImage1D" );
}

static void QGLAPI qglCheckedTexImage2D( GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const GLvoid *pixels ) {
	dllTexImage2D( target, level, internalformat, width, height, border, format, type, pixels );
	QGL_CHECK_GL( "glTexImage2D" );
}

static void QGLAPI qglCheckedTexParameterf( GLenum target, GLenum pname, GLfloat param ) {
	dllTexParameterf( target, pname, param );
	QGL_CHECK_GL( "glTexParameterf" );
}

static void QGLAPI qglCheckedTexParameterfv( GLenum target, GLenum pname, const GLfloat *params ) {
	dllTexParameterfv( target, pname, params );
	QGL_CHECK_GL( "glTexParameterfv" );
}

static void QGLAPI qglCheckedTexParameteri( GLenum target, GLenum pname, GLint param ) {
	dllTexParameteri( target, pname, param );
	QGL_CHECK_GL( "glTexParameteri" );
}

static void QGLAPI qglCheckedTexParameteriv( GLenum target, GLenum pname, const GLint *params ) {
	dllTexParameteriv( target, pname, params );
	QGL_CHECK_GL( "glTexParameteriv" );
}

static void QGLAPI qglCheckedTexSubImage1D( GLenum target, GLint level, GLint xoffset, GLsizei width, GLenum format, GLenum type, const GLvoid *pixels ) {
	dllTexSubImage1D( target, level, xoffset, width, format, type, pixels );
	QGL_CHECK_GL( "glTexSubImage1D" );
}

static void QGLAPI qglCheckedTexSubImage2D( GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLenum type, const GLvoid *pixels ) {
	dllTexSubImage2D( target, level, xoffset, yoffset, width, height, format, type, pixels );
	QGL_CHECK_GL( "glTexSubImage2D" );
}

static void QGLAPI qglCheckedTranslated( GLdouble x, GLdouble y, GLdouble z ) {
	dllTranslated( x, y, z );
	QGL_CHECK_GL( "glTranslated" );
}

static void QGLAPI qglCheckedTranslatef( GLfloat x, GLfloat y, GLfloat z ) {
	dllTranslatef( x, y, z );
	QGL_CHECK_GL( "glTranslatef" );
}

static void QGLAPI qglCheckedVertex2d( GLdouble x, GLdouble y ) {
	dllVertex2d( x, y );
	QGL_CHECK_GL( "glVertex2d" );
}

static void QGLAPI qglCheckedVertex2dv( const GLdouble *v ) {
	dllVertex2dv( v );
	QGL_CHECK_GL( "glVertex2dv" );
}

static void QGLAPI qglCheckedVertex2f( GLfloat x, GLfloat y ) {
	dllVertex2f( x, y );
	QGL_CHECK_GL( "glVertex2f" );
}

static void QGLAPI qglCheckedVertex2fv( const GLfloat *v ) {
	dllVertex2fv( v );
	QGL_CHECK_GL( "glVertex2fv" );
}

static void QGLAPI qglCheckedVertex2i( GLint x, GLint y ) {
	dllVertex2i( x, y );
	QGL_CHECK_GL( "glVertex2i" );
}

static void QGLAPI qglCheckedVertex2iv( const GLint *v ) {
	dllVertex2iv( v );
	QGL_CHECK_GL( "glVertex2iv" );
}

static void QGLAPI qglCheckedVertex2s( GLshort x, GLshort y ) {
	dllVertex2s( x, y );
	QGL_CHECK_GL( "glVertex2s" );
}

static void QGLAPI qglCheckedVertex2sv( const GLshort *v ) {
	dllVertex2sv( v );
	QGL_CHECK_GL( "glVertex2sv" );
}

static void QGLAPI qglCheckedVertex3d( GLdouble x, GLdouble y, GLdouble z ) {
	dllVertex3d( x, y, z );
	QGL_CHECK_GL( "glVertex3d" );
}

static void QGLAPI qglCheckedVertex3dv( const GLdouble *v ) {
	dllVertex3dv( v );
	QGL_CHECK_GL( "glVertex3dv" );
}

static void QGLAPI qglCheckedVertex3f( GLfloat x, GLfloat y, GLfloat z ) {
	dllVertex3f( x, y, z );
	QGL_CHECK_GL( "glVertex3f" );
}

static void QGLAPI qglCheckedVertex3fv( const GLfloat *v ) {
	dllVertex3fv( v );
	QGL_CHECK_GL( "glVertex3fv" );
}

static void QGLAPI qglCheckedVertex3i( GLint x, GLint y, GLint z ) {
	dllVertex3i( x, y, z );
	QGL_CHECK_GL( "glVertex3i" );
}

static void QGLAPI qglCheckedVertex3iv( const GLint *v ) {
	dllVertex3iv( v );
	QGL_CHECK_GL( "glVertex3iv" );
}

static void QGLAPI qglCheckedVertex3s( GLshort x, GLshort y, GLshort z ) {
	dllVertex3s( x, y, z );
	QGL_CHECK_GL( "glVertex3s" );
}

static void QGLAPI qglCheckedVertex3sv( const GLshort *v ) {
	dllVertex3sv( v );
	QGL_CHECK_GL( "glVertex3sv" );
}

static void QGLAPI qglCheckedVertex4d( GLdouble x, GLdouble y, GLdouble z, GLdouble w ) {
	dllVertex4d( x, y, z, w );
	QGL_CHECK_GL( "glVertex4d" );
}

static void QGLAPI qglCheckedVertex4dv( const GLdouble *v ) {
	dllVertex4dv( v );
	QGL_CHECK_GL( "glVertex4dv" );
}

static void QGLAPI qglCheckedVertex4f( GLfloat x, GLfloat y, GLfloat z, GLfloat w ) {
	dllVertex4f( x, y, z, w );
	QGL_CHECK_GL( "glVertex4f" );
}

static void QGLAPI qglCheckedVertex4fv( const GLfloat *v ) {
	dllVertex4fv( v );
	QGL_CHECK_GL( "glVertex4fv" );
}

static void QGLAPI qglCheckedVertex4i( GLint x, GLint y, GLint z, GLint w ) {
	dllVertex4i( x, y, z, w );
	QGL_CHECK_GL( "glVertex4i" );
}

static void QGLAPI qglCheckedVertex4iv( const GLint *v ) {
	dllVertex4iv( v );
	QGL_CHECK_GL( "glVertex4iv" );
}

static void QGLAPI qglCheckedVertex4s( GLshort x, GLshort y, GLshort z, GLshort w ) {
	dllVertex4s( x, y, z, w );
	QGL_CHECK_GL( "glVertex4s" );
}

static void QGLAPI qglCheckedVertex4sv( const GLshort *v ) {
	dllVertex4sv( v );
	QGL_CHECK_GL( "glVertex4sv" );
}

static void QGLAPI qglCheckedVertexPointer( GLint size, GLenum type, GLsizei stride, const GLvoid *pointer ) {
	dllVertexPointer( size, type, stride, pointer );
	QGL_CHECK_GL( "glVertexPointer" );
}

static void QGLAPI qglCheckedViewport( GLint x, GLint y, GLsizei width, GLsizei height ) {
	dllViewport( x, y, width, height );
	QGL_CHECK_GL( "glViewport" );
}

static BOOL WINAPI qwglCheckedCopyContext( HGLRC hglrcSrc, HGLRC hglrcDst, UINT mask ) {
	BOOL result = dllwglCopyContext( hglrcSrc, hglrcDst, mask );
	QGL_CHECK_WGL( "wglCopyContext" );
	return result;
}

static HGLRC WINAPI qwglCheckedCreateContext( HDC hdc ) {
	HGLRC result = dllwglCreateContext( hdc );
	QGL_CHECK_WGL( "wglCreateContext" );
	return result;
}

static HGLRC WINAPI qwglCheckedCreateLayerContext( HDC hdc, int iLayerPlane ) {
	HGLRC result = dllwglCreateLayerContext( hdc, iLayerPlane );
	QGL_CHECK_WGL( "wglCreateLayerContext" );
	return result;
}

static BOOL WINAPI qwglCheckedDeleteContext( HGLRC hglrc ) {
	BOOL result = dllwglDeleteContext( hglrc );
	QGL_CHECK_WGL( "wglDeleteContext" );
	return result;
}

static HGLRC WINAPI qwglCheckedGetCurrentContext( VOID ) {
	HGLRC result = dllwglGetCurrentContext();
	QGL_CHECK_WGL( "wglGetCurrentContext" );
	return result;
}

static HDC WINAPI qwglCheckedGetCurrentDC( VOID ) {
	HDC result = dllwglGetCurrentDC();
	QGL_CHECK_WGL( "wglGetCurrentDC" );
	return result;
}

static PROC WINAPI qwglCheckedGetProcAddress( LPCSTR lpszProc ) {
	PROC result = dllwglGetProcAddress( lpszProc );
	QGL_CHECK_WGL( "wglGetProcAddress" );
	return result;
}

static BOOL WINAPI qwglCheckedMakeCurrent( HDC hdc, HGLRC hglrc ) {
	BOOL result = dllwglMakeCurrent( hdc, hglrc );
	QGL_CHECK_WGL( "wglMakeCurrent" );
	return result;
}

static BOOL WINAPI qwglCheckedShareLists( HGLRC hglrc1, HGLRC hglrc2 ) {
	BOOL result = dllwglShareLists( hglrc1, hglrc2 );
	QGL_CHECK_WGL( "wglShareLists" );
	return result;
}

static BOOL WINAPI qwglCheckedUseFontBitmaps( HDC hdc, DWORD first, DWORD count, DWORD listBase ) {
	BOOL result = dllwglUseFontBitmaps( hdc, first, count, listBase );
	QGL_CHECK_WGL( "wglUseFontBitmaps" );
	return result;
}

static BOOL WINAPI qwglCheckedUseFontOutlines( HDC hdc, DWORD first, DWORD count, DWORD listBase, FLOAT deviation, FLOAT extrusion, int format, LPGLYPHMETRICSFLOAT lpgmf ) {
	BOOL result = dllwglUseFontOutlines( hdc, first, count, listBase, deviation, extrusion, format, lpgmf );
	QGL_CHECK_WGL( "wglUseFontOutlines" );
	return result;
}

static BOOL WINAPI qwglCheckedDescribeLayerPlane( HDC hdc, int iPixelFormat, int iLayerPlane, UINT nBytes, LPLAYERPLANEDESCRIPTOR plpd ) {
	BOOL result = dllwglDescribeLayerPlane( hdc, iPixelFormat, iLayerPlane, nBytes, plpd );
	QGL_CHECK_WGL( "wglDescribeLayerPlane" );
	return result;
}

static int WINAPI qwglCheckedSetLayerPaletteEntries( HDC hdc, int iLayerPlane, int iStart, int cEntries, CONST COLORREF *pcr ) {
	int result = dllwglSetLayerPaletteEntries( hdc, iLayerPlane, iStart, cEntries, pcr );
	QGL_CHECK_WGL( "wglSetLayerPaletteEntries" );
	return result;
}

static int WINAPI qwglCheckedGetLayerPaletteEntries( HDC hdc, int iLayerPlane, int iStart, int cEntries, COLORREF *pcr ) {
	int result = dllwglGetLayerPaletteEntries( hdc, iLayerPlane, iStart, cEntries, pcr );
	QGL_CHECK_WGL( "wglGetLayerPaletteEntries" );
	return result;
}

static BOOL WINAPI qwglCheckedRealizeLayerPalette( HDC hdc, int iLayerPlane, BOOL bRealize ) {
	BOOL result = dllwglRealizeLayerPalette( hdc, iLayerPlane, bRealize );
	QGL_CHECK_WGL( "wglRealizeLayerPalette" );
	return result;
}

static BOOL WINAPI qwglCheckedSwapLayerBuffers( HDC hdc, UINT fuPlanes ) {
	BOOL result = dllwglSwapLayerBuffers( hdc, fuPlanes );
	QGL_CHECK_WGL( "wglSwapLayerBuffers" );
	return result;
}

static void QGLAPI qglCheckedActiveTextureARB( GLenum texture ) {
	dllActiveTextureARB( texture );
	QGL_CHECK_GL( "glActiveTextureARB" );
}

static void QGLAPI qglCheckedAlphaFragmentOp1ATI( GLenum op, GLuint dst, GLuint dstMod, GLuint arg1, GLuint arg1Rep, GLuint arg1Mod ) {
	dllAlphaFragmentOp1ATI( op, dst, dstMod, arg1, arg1Rep, arg1Mod );
	QGL_CHECK_GL( "glAlphaFragmentOp1ATI" );
}

static void QGLAPI qglCheckedAlphaFragmentOp2ATI( GLenum op, GLuint dst, GLuint dstMod, GLuint arg1, GLuint arg1Rep, GLuint arg1Mod, GLuint arg2, GLuint arg2Rep, GLuint arg2Mod ) {
	dllAlphaFragmentOp2ATI( op, dst, dstMod, arg1, arg1Rep, arg1Mod, arg2, arg2Rep, arg2Mod );
	QGL_CHECK_GL( "glAlphaFragmentOp2ATI" );
}

static void QGLAPI qglCheckedAlphaFragmentOp3ATI( GLenum op, GLuint dst, GLuint dstMod, GLuint arg1, GLuint arg1Rep, GLuint arg1Mod, GLuint arg2, GLuint arg2Rep, GLuint arg2Mod, GLuint arg3, GLuint arg3Rep, GLuint arg3Mod ) {
	dllAlphaFragmentOp3ATI( op, dst, dstMod, arg1, arg1Rep, arg1Mod, arg2, arg2Rep, arg2Mod, arg3, arg3Rep, arg3Mod );
	QGL_CHECK_GL( "glAlphaFragmentOp3ATI" );
}

static void QGLAPI qglCheckedArrayObjectATI( GLenum array, GLint size, GLenum type, GLsizei stride, GLuint buffer, GLuint offset ) {
	dllArrayObjectATI( array, size, type, stride, buffer, offset );
	QGL_CHECK_GL( "glArrayObjectATI" );
}

static void QGLAPI qglCheckedBeginFragmentShaderATI( void ) {
	dllBeginFragmentShaderATI();
	QGL_CHECK_GL( "glBeginFragmentShaderATI" );
}

static void QGLAPI qglCheckedBindBufferARB( GLenum target, GLuint buffer ) {
	dllBindBufferARB( target, buffer );
	QGL_CHECK_GL( "glBindBufferARB" );
}

static void QGLAPI qglCheckedBindFragmentShaderATI( GLuint id ) {
	dllBindFragmentShaderATI( id );
	QGL_CHECK_GL( "glBindFragmentShaderATI" );
}

static void QGLAPI qglCheckedBindProgramARB( GLenum target, GLuint program ) {
	dllBindProgramARB( target, program );
	QGL_CHECK_GL( "glBindProgramARB" );
}

static void QGLAPI qglCheckedBufferDataARB( GLenum target, GLsizei size, const GLvoid *data, GLenum usage ) {
	dllBufferDataARB( target, size, data, usage );
	QGL_CHECK_GL( "glBufferDataARB" );
}

static void QGLAPI qglCheckedBufferSubDataARB( GLenum target, GLint offset, GLsizei size, const GLvoid *data ) {
	dllBufferSubDataARB( target, offset, size, data );
	QGL_CHECK_GL( "glBufferSubDataARB" );
}

static void QGLAPI qglCheckedClientActiveTextureARB( GLenum texture ) {
	dllClientActiveTextureARB( texture );
	QGL_CHECK_GL( "glClientActiveTextureARB" );
}

static void QGLAPI qglCheckedColorFragmentOp1ATI( GLenum op, GLuint dst, GLuint dstMask, GLuint dstMod, GLuint arg1, GLuint arg1Rep, GLuint arg1Mod ) {
	dllColorFragmentOp1ATI( op, dst, dstMask, dstMod, arg1, arg1Rep, arg1Mod );
	QGL_CHECK_GL( "glColorFragmentOp1ATI" );
}

static void QGLAPI qglCheckedColorFragmentOp2ATI( GLenum op, GLuint dst, GLuint dstMask, GLuint dstMod, GLuint arg1, GLuint arg1Rep, GLuint arg1Mod, GLuint arg2, GLuint arg2Rep, GLuint arg2Mod ) {
	dllColorFragmentOp2ATI( op, dst, dstMask, dstMod, arg1, arg1Rep, arg1Mod, arg2, arg2Rep, arg2Mod );
	QGL_CHECK_GL( "glColorFragmentOp2ATI" );
}

static void QGLAPI qglCheckedColorFragmentOp3ATI( GLenum op, GLuint dst, GLuint dstMask, GLuint dstMod, GLuint arg1, GLuint arg1Rep, GLuint arg1Mod, GLuint arg2, GLuint arg2Rep, GLuint arg2Mod, GLuint arg3, GLuint arg3Rep, GLuint arg3Mod ) {
	dllColorFragmentOp3ATI( op, dst, dstMask, dstMod, arg1, arg1Rep, arg1Mod, arg2, arg2Rep, arg2Mod, arg3, arg3Rep, arg3Mod );
	QGL_CHECK_GL( "glColorFragmentOp3ATI" );
}

static void QGLAPI qglCheckedCombinerInputNV( GLenum stage, GLenum portion, GLenum variable, GLenum input, GLenum mapping, GLenum componentUsage ) {
	dllCombinerInputNV( stage, portion, variable, input, mapping, componentUsage );
	QGL_CHECK_GL( "glCombinerInputNV" );
}

static void QGLAPI qglCheckedCombinerOutputNV( GLenum stage, GLenum portion, GLenum abOutput, GLenum cdOutput, GLenum sumOutput, GLenum scale, GLenum bias, GLboolean abDotProduct, GLboolean cdDotProduct, GLboolean muxSum ) {
	dllCombinerOutputNV( stage, portion, abOutput, cdOutput, sumOutput, scale, bias, abDotProduct, cdDotProduct, muxSum );
	QGL_CHECK_GL( "glCombinerOutputNV" );
}

static void QGLAPI qglCheckedCombinerParameterfNV( GLenum pname, GLfloat param ) {
	dllCombinerParameterfNV( pname, param );
	QGL_CHECK_GL( "glCombinerParameterfNV" );
}

static void QGLAPI qglCheckedCombinerParameterfvNV( GLenum pname, const GLfloat *params ) {
	dllCombinerParameterfvNV( pname, params );
	QGL_CHECK_GL( "glCombinerParameterfvNV" );
}

static void QGLAPI qglCheckedCombinerParameteriNV( GLenum pname, GLint param ) {
	dllCombinerParameteriNV( pname, param );
	QGL_CHECK_GL( "glCombinerParameteriNV" );
}

static void QGLAPI qglCheckedCombinerParameterivNV( GLenum pname, const GLint *params ) {
	dllCombinerParameterivNV( pname, params );
	QGL_CHECK_GL( "glCombinerParameterivNV" );
}

static void QGLAPI qglCheckedCombinerStageParameterfvNV( GLenum stage, GLenum pname, const GLfloat *params ) {
	dllCombinerStageParameterfvNV( stage, pname, params );
	QGL_CHECK_GL( "glCombinerStageParameterfvNV" );
}

static void QGLAPI qglCheckedCompressedTexImage1DARB( GLenum target, GLint level, GLenum internalformat, GLsizei width, GLint border, GLsizei imageSize, const GLvoid *data ) {
	dllCompressedTexImage1DARB( target, level, internalformat, width, border, imageSize, data );
	QGL_CHECK_GL( "glCompressedTexImage1DARB" );
}

static void QGLAPI qglCheckedCompressedTexImage2DARB( GLenum target, GLint level, GLenum internalformat, GLsizei width, GLsizei height, GLint border, GLsizei imageSize, const GLvoid *data ) {
	dllCompressedTexImage2DARB( target, level, internalformat, width, height, border, imageSize, data );
	QGL_CHECK_GL( "glCompressedTexImage2DARB" );
}

static void QGLAPI qglCheckedCompressedTexImage3DARB( GLenum target, GLint level, GLenum internalformat, GLsizei width, GLsizei height, GLsizei depth, GLint border, GLsizei imageSize, const GLvoid *data ) {
	dllCompressedTexImage3DARB( target, level, internalformat, width, height, depth, border, imageSize, data );
	QGL_CHECK_GL( "glCompressedTexImage3DARB" );
}

static void QGLAPI qglCheckedCompressedTexSubImage1D( GLenum target, GLint level, GLint xoffset, GLsizei width, GLenum format, GLsizei imageSize, const GLvoid *data ) {
	dllCompressedTexSubImage1D( target, level, xoffset, width, format, imageSize, data );
	QGL_CHECK_GL( "glCompressedTexSubImage1DARB" );
}

static void QGLAPI qglCheckedCompressedTexSubImage2DARB( GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLsizei imageSize, const GLvoid *data ) {
	dllCompressedTexSubImage2DARB( target, level, xoffset, yoffset, width, height, format, imageSize, data );
	QGL_CHECK_GL( "glCompressedTexSubImage2DARB" );
}

static void QGLAPI qglCheckedCompressedTexSubImage3DARB( GLenum target, GLint level, GLint xoffset, GLint yoffset, GLint zoffset, GLsizei width, GLsizei height, GLsizei depth, GLenum format, GLsizei imageSize, const GLvoid *data ) {
	dllCompressedTexSubImage3DARB( target, level, xoffset, yoffset, zoffset, width, height, depth, format, imageSize, data );
	QGL_CHECK_GL( "glCompressedTexSubImage3DARB" );
}

static void QGLAPI qglCheckedDeleteBuffersARB( GLsizei n, const GLuint *buffers ) {
	dllDeleteBuffersARB( n, buffers );
	QGL_CHECK_GL( "glDeleteBuffersARB" );
}

static void QGLAPI qglCheckedDeleteFencesNV( GLsizei n, const GLuint *fences ) {
	dllDeleteFencesNV( n, fences );
	QGL_CHECK_GL( "glDeleteFencesNV" );
}

static void QGLAPI qglCheckedDeleteFragmentShaderATI( GLuint id ) {
	dllDeleteFragmentShaderATI( id );
	QGL_CHECK_GL( "glDeleteFragmentShaderATI" );
}

static void QGLAPI qglCheckedDeleteProgramsARB( GLsizei n, const GLuint *programs ) {
	dllDeleteProgramsARB( n, programs );
	QGL_CHECK_GL( "glDeleteProgramsARB" );
}

static void QGLAPI qglCheckedDisableVertexAttribArrayARB( GLuint index ) {
	dllDisableVertexAttribArrayARB( index );
	QGL_CHECK_GL( "glDisableVertexAttribArrayARB" );
}

static void QGLAPI qglCheckedDrawElementArrayATI( GLenum mode, GLsizei count ) {
	dllDrawElementArrayATI( mode, count );
	QGL_CHECK_GL( "glDrawElementArrayATI" );
}

static void QGLAPI qglCheckedDrawRangeElementArrayATI( GLenum mode, GLuint start, GLuint end, GLsizei count ) {
	dllDrawRangeElementArrayATI( mode, start, end, count );
	QGL_CHECK_GL( "glDrawRangeElementArrayATI" );
}

static void QGLAPI qglCheckedDrawRangeElementsEXT( GLenum mode, GLuint start, GLuint end, GLsizei count, GLenum type, const GLvoid *indices ) {
	dllDrawRangeElementsEXT( mode, start, end, count, type, indices );
	QGL_CHECK_GL( "glDrawRangeElementsEXT" );
}

static void QGLAPI qglCheckedElementPointerATI( GLenum type, const GLvoid *pointer ) {
	dllElementPointerATI( type, pointer );
	QGL_CHECK_GL( "glElementPointerATI" );
}

static void QGLAPI qglCheckedEnableVertexAttribArrayARB( GLuint index ) {
	dllEnableVertexAttribArrayARB( index );
	QGL_CHECK_GL( "glEnableVertexAttribArrayARB" );
}

static void QGLAPI qglCheckedEndFragmentShaderATI( void ) {
	dllEndFragmentShaderATI();
	QGL_CHECK_GL( "glEndFragmentShaderATI" );
}

static void QGLAPI qglCheckedFinalCombinerInputNV( GLenum variable, GLenum input, GLenum mapping, GLenum componentUsage ) {
	dllFinalCombinerInputNV( variable, input, mapping, componentUsage );
	QGL_CHECK_GL( "glFinalCombinerInputNV" );
}

static void QGLAPI qglCheckedFinishFenceNV( GLuint fence ) {
	dllFinishFenceNV( fence );
	QGL_CHECK_GL( "glFinishFenceNV" );
}

static void QGLAPI qglCheckedFlushVertexArrayRangeNV( void ) {
	dllFlushVertexArrayRangeNV();
	QGL_CHECK_GL( "glFlushVertexArrayRangeNV" );
}

static void QGLAPI qglCheckedFreeObjectBufferATI( GLuint buffer ) {
	dllFreeObjectBufferATI( buffer );
	QGL_CHECK_GL( "glFreeObjectBufferATI" );
}

static void QGLAPI qglCheckedGenBuffersARB( GLsizei n, GLuint *buffers ) {
	dllGenBuffersARB( n, buffers );
	QGL_CHECK_GL( "glGenBuffersARB" );
}

static void QGLAPI qglCheckedGenFencesNV( GLsizei n, GLuint *fences ) {
	dllGenFencesNV( n, fences );
	QGL_CHECK_GL( "glGenFencesNV" );
}

static GLuint QGLAPI qglCheckedGenFragmentShadersATI( GLuint range ) {
	GLuint result = dllGenFragmentShadersATI( range );
	QGL_CHECK_GL( "glGenFragmentShadersATI" );
	return result;
}

static void QGLAPI qglCheckedGenProgramsARB( GLsizei n, GLuint *programs ) {
	dllGenProgramsARB( n, programs );
	QGL_CHECK_GL( "glGenProgramsARB" );
}

static void QGLAPI qglCheckedGetArrayObjectfvATI( GLenum array, GLenum pname, GLfloat *params ) {
	dllGetArrayObjectfvATI( array, pname, params );
	QGL_CHECK_GL( "glGetArrayObjectfvATI" );
}

static void QGLAPI qglCheckedGetArrayObjectivATI( GLenum array, GLenum pname, GLint *params ) {
	dllGetArrayObjectivATI( array, pname, params );
	QGL_CHECK_GL( "glGetArrayObjectivATI" );
}

static void QGLAPI qglCheckedGetBufferParameterivARB( GLenum target, GLenum pname, GLint *params ) {
	dllGetBufferParameterivARB( target, pname, params );
	QGL_CHECK_GL( "glGetBufferParameterivARB" );
}

static void QGLAPI qglCheckedGetBufferPointervARB( GLenum target, GLenum pname, GLvoid **params ) {
	dllGetBufferPointervARB( target, pname, params );
	QGL_CHECK_GL( "glGetBufferPointervARB" );
}

static void QGLAPI qglCheckedGetBufferSubDataARB( GLenum target, GLint offset, GLsizei size, GLvoid *data ) {
	dllGetBufferSubDataARB( target, offset, size, data );
	QGL_CHECK_GL( "glGetBufferSubDataARB" );
}

static void QGLAPI qglCheckedGetCombinerInputParameterfvNV( GLenum stage, GLenum portion, GLenum variable, GLenum pname, GLfloat *params ) {
	dllGetCombinerInputParameterfvNV( stage, portion, variable, pname, params );
	QGL_CHECK_GL( "glGetCombinerInputParameterfvNV" );
}

static void QGLAPI qglCheckedGetCombinerInputParameterivNV( GLenum stage, GLenum portion, GLenum variable, GLenum pname, GLint *params ) {
	dllGetCombinerInputParameterivNV( stage, portion, variable, pname, params );
	QGL_CHECK_GL( "glGetCombinerInputParameterivNV" );
}

static void QGLAPI qglCheckedGetCombinerOutputParameterfvNV( GLenum stage, GLenum portion, GLenum pname, GLfloat *params ) {
	dllGetCombinerOutputParameterfvNV( stage, portion, pname, params );
	QGL_CHECK_GL( "glGetCombinerOutputParameterfvNV" );
}

static void QGLAPI qglCheckedGetCombinerOutputParameterivNV( GLenum stage, GLenum portion, GLenum pname, GLint *params ) {
	dllGetCombinerOutputParameterivNV( stage, portion, pname, params );
	QGL_CHECK_GL( "glGetCombinerOutputParameterivNV" );
}

static void QGLAPI qglCheckedGetCombinerStageParameterfvNV( GLenum stage, GLenum pname, GLfloat *params ) {
	dllGetCombinerStageParameterfvNV( stage, pname, params );
	QGL_CHECK_GL( "glGetCombinerStageParameterfvNV" );
}

static void QGLAPI qglCheckedGetCompressedTexImage( GLenum target, GLint level, GLvoid *img ) {
	dllGetCompressedTexImage( target, level, img );
	QGL_CHECK_GL( "glGetCompressedTexImageARB" );
}

static void QGLAPI qglCheckedGetFenceivNV( GLuint fence, GLenum pname, GLint *params ) {
	dllGetFenceivNV( fence, pname, params );
	QGL_CHECK_GL( "glGetFenceivNV" );
}

static void QGLAPI qglCheckedGetFinalCombinerInputParameterfvNV( GLenum variable, GLenum pname, GLfloat *params ) {
	dllGetFinalCombinerInputParameterfvNV( variable, pname, params );
	QGL_CHECK_GL( "glGetFinalCombinerInputParameterfvNV" );
}

static void QGLAPI qglCheckedGetFinalCombinerInputParameterivNV( GLenum variable, GLenum pname, GLint *params ) {
	dllGetFinalCombinerInputParameterivNV( variable, pname, params );
	QGL_CHECK_GL( "glGetFinalCombinerInputParameterivNV" );
}

static void QGLAPI qglCheckedGetObjectBufferfvATI( GLuint buffer, GLenum pname, GLfloat *params ) {
	dllGetObjectBufferfvATI( buffer, pname, params );
	QGL_CHECK_GL( "glGetObjectBufferfvATI" );
}

static void QGLAPI qglCheckedGetObjectBufferivATI( GLuint buffer, GLenum pname, GLint *params ) {
	dllGetObjectBufferivATI( buffer, pname, params );
	QGL_CHECK_GL( "glGetObjectBufferivATI" );
}

static void QGLAPI qglCheckedGetProgramEnvParameterdvARB( GLenum target, GLuint index, GLdouble *params ) {
	dllGetProgramEnvParameterdvARB( target, index, params );
	QGL_CHECK_GL( "glGetProgramEnvParameterdvARB" );
}

static void QGLAPI qglCheckedGetProgramEnvParameterfvARB( GLenum target, GLuint index, GLfloat *params ) {
	dllGetProgramEnvParameterfvARB( target, index, params );
	QGL_CHECK_GL( "glGetProgramEnvParameterfvARB" );
}

static void QGLAPI qglCheckedGetProgramLocalParameterdvARB( GLenum target, GLuint index, GLdouble *params ) {
	dllGetProgramLocalParameterdvARB( target, index, params );
	QGL_CHECK_GL( "glGetProgramLocalParameterdvARB" );
}

static void QGLAPI qglCheckedGetProgramLocalParameterfvARB( GLenum target, GLuint index, GLfloat *params ) {
	dllGetProgramLocalParameterfvARB( target, index, params );
	QGL_CHECK_GL( "glGetProgramLocalParameterfvARB" );
}

static void QGLAPI qglCheckedGetProgramStringARB( GLenum target, GLenum pname, GLvoid *string ) {
	dllGetProgramStringARB( target, pname, string );
	QGL_CHECK_GL( "glGetProgramStringARB" );
}

static void QGLAPI qglCheckedGetProgramivARB( GLenum target, GLenum pname, GLint *params ) {
	dllGetProgramivARB( target, pname, params );
	QGL_CHECK_GL( "glGetProgramivARB" );
}

static void QGLAPI qglCheckedGetVariantArrayObjectfvATI( GLuint id, GLenum pname, GLfloat *params ) {
	dllGetVariantArrayObjectfvATI( id, pname, params );
	QGL_CHECK_GL( "glGetVariantArrayObjectfvATI" );
}

static void QGLAPI qglCheckedGetVariantArrayObjectivATI( GLuint id, GLenum pname, GLint *params ) {
	dllGetVariantArrayObjectivATI( id, pname, params );
	QGL_CHECK_GL( "glGetVariantArrayObjectivATI" );
}

static void QGLAPI qglCheckedGetVertexAttribPointervARB( GLuint index, GLenum pname, GLvoid **pointer ) {
	dllGetVertexAttribPointervARB( index, pname, pointer );
	QGL_CHECK_GL( "glGetVertexAttribPointervARB" );
}

static void QGLAPI qglCheckedGetVertexAttribdvARB( GLuint index, GLenum pname, GLdouble *params ) {
	dllGetVertexAttribdvARB( index, pname, params );
	QGL_CHECK_GL( "glGetVertexAttribdvARB" );
}

static void QGLAPI qglCheckedGetVertexAttribfvARB( GLuint index, GLenum pname, GLfloat *params ) {
	dllGetVertexAttribfvARB( index, pname, params );
	QGL_CHECK_GL( "glGetVertexAttribfvARB" );
}

static void QGLAPI qglCheckedGetVertexAttribivARB( GLuint index, GLenum pname, GLint *params ) {
	dllGetVertexAttribivARB( index, pname, params );
	QGL_CHECK_GL( "glGetVertexAttribivARB" );
}

static GLboolean QGLAPI qglCheckedIsBufferARB( GLuint buffer ) {
	GLboolean result = dllIsBufferARB( buffer );
	QGL_CHECK_GL( "glIsBufferARB" );
	return result;
}

static GLboolean QGLAPI qglCheckedIsFenceNV( GLuint fence ) {
	GLboolean result = dllIsFenceNV( fence );
	QGL_CHECK_GL( "glIsFenceNV" );
	return result;
}

static GLboolean QGLAPI qglCheckedIsObjectBufferATI( GLuint buffer ) {
	GLboolean result = dllIsObjectBufferATI( buffer );
	QGL_CHECK_GL( "glIsObjectBufferATI" );
	return result;
}

static GLboolean QGLAPI qglCheckedIsProgramARB( GLuint program ) {
	GLboolean result = dllIsProgramARB( program );
	QGL_CHECK_GL( "glIsProgramARB" );
	return result;
}

static void QGLAPI qglCheckedLockArraysEXT( GLint first, GLsizei count ) {
	dllLockArraysEXT( first, count );
	QGL_CHECK_GL( "glLockArraysEXT" );
}

static GLvoid *QGLAPI qglCheckedMapBufferARB( GLenum target, GLenum access ) {
	GLvoid *result = dllMapBufferARB( target, access );
	QGL_CHECK_GL( "glMapBufferARB" );
	return result;
}

static GLuint QGLAPI qglCheckedNewObjectBufferATI( GLsizei size, const GLvoid *pointer, GLenum usage ) {
	GLuint result = dllNewObjectBufferATI( size, pointer, usage );
	QGL_CHECK_GL( "glNewObjectBufferATI" );
	return result;
}

static void QGLAPI qglCheckedPNTrianglesfATI( GLenum pname, GLfloat param ) {
	dllPNTrianglesfATI( pname, param );
	QGL_CHECK_GL( "glPNTrianglesfATI" );
}

static void QGLAPI qglCheckedPNTrianglesiATI( GLenum pname, GLint param ) {
	dllPNTrianglesiATI( pname, param );
	QGL_CHECK_GL( "glPNTrianglesiATI" );
}

static void QGLAPI qglCheckedPassTexCoordATI( GLuint dst, GLuint coord, GLenum swizzle ) {
	dllPassTexCoordATI( dst, coord, swizzle );
	QGL_CHECK_GL( "glPassTexCoordATI" );
}

static void QGLAPI qglCheckedProgramEnvParameter4dARB( GLenum target, GLuint index, GLdouble x, GLdouble y, GLdouble z, GLdouble w ) {
	dllProgramEnvParameter4dARB( target, index, x, y, z, w );
	QGL_CHECK_GL( "glProgramEnvParameter4dARB" );
}

static void QGLAPI qglCheckedProgramEnvParameter4dvARB( GLenum target, GLuint index, const GLdouble *params ) {
	dllProgramEnvParameter4dvARB( target, index, params );
	QGL_CHECK_GL( "glProgramEnvParameter4dvARB" );
}

static void QGLAPI qglCheckedProgramEnvParameter4fARB( GLenum target, GLuint index, GLfloat x, GLfloat y, GLfloat z, GLfloat w ) {
	dllProgramEnvParameter4fARB( target, index, x, y, z, w );
	QGL_CHECK_GL( "glProgramEnvParameter4fARB" );
}

static void QGLAPI qglCheckedProgramEnvParameter4fvARB( GLenum target, GLuint index, const GLfloat *params ) {
	dllProgramEnvParameter4fvARB( target, index, params );
	QGL_CHECK_GL( "glProgramEnvParameter4fvARB" );
}

static void QGLAPI qglCheckedProgramLocalParameter4dARB( GLenum target, GLuint index, GLdouble x, GLdouble y, GLdouble z, GLdouble w ) {
	dllProgramLocalParameter4dARB( target, index, x, y, z, w );
	QGL_CHECK_GL( "glProgramLocalParameter4dARB" );
}

static void QGLAPI qglCheckedProgramLocalParameter4dvARB( GLenum target, GLuint index, const GLdouble *params ) {
	dllProgramLocalParameter4dvARB( target, index, params );
	QGL_CHECK_GL( "glProgramLocalParameter4dvARB" );
}

static void QGLAPI qglCheckedProgramLocalParameter4fARB( GLenum target, GLuint index, GLfloat x, GLfloat y, GLfloat z, GLfloat w ) {
	dllProgramLocalParameter4fARB( target, index, x, y, z, w );
	QGL_CHECK_GL( "glProgramLocalParameter4fARB" );
}

static void QGLAPI qglCheckedProgramLocalParameter4fvARB( GLenum target, GLuint index, const GLfloat *params ) {
	dllProgramLocalParameter4fvARB( target, index, params );
	QGL_CHECK_GL( "glProgramLocalParameter4fvARB" );
}

static void QGLAPI qglCheckedProgramStringARB( GLenum target, GLenum format, GLsizei len, const GLvoid *string ) {
	dllProgramStringARB( target, format, len, string );
	QGL_CHECK_GL( "glProgramStringARB" );
}

static void QGLAPI qglCheckedSampleMapATI( GLuint dst, GLuint interp, GLenum swizzle ) {
	dllSampleMapATI( dst, interp, swizzle );
	QGL_CHECK_GL( "glSampleMapATI" );
}

static void QGLAPI qglCheckedSetFenceNV( GLuint fence, GLenum condition ) {
	dllSetFenceNV( fence, condition );
	QGL_CHECK_GL( "glSetFenceNV" );
}

static void QGLAPI qglCheckedSetFragmentShaderConstantATI( GLuint dst, const GLfloat *value ) {
	dllSetFragmentShaderConstantATI( dst, value );
	QGL_CHECK_GL( "glSetFragmentShaderConstantATI" );
}

static GLboolean QGLAPI qglCheckedTestFenceNV( GLuint fence ) {
	GLboolean result = dllTestFenceNV( fence );
	QGL_CHECK_GL( "glTestFenceNV" );
	return result;
}

static void QGLAPI qglCheckedUnlockArraysEXT( void ) {
	dllUnlockArraysEXT();
	QGL_CHECK_GL( "glUnlockArraysEXT" );
}

static GLboolean QGLAPI qglCheckedUnmapBufferARB( GLenum target ) {
	GLboolean result = dllUnmapBufferARB( target );
	QGL_CHECK_GL( "glUnmapBufferARB" );
	return result;
}

static void QGLAPI qglCheckedUpdateObjectBufferATI( GLuint buffer, GLuint offset, GLsizei size, const GLvoid *pointer, GLenum preserve ) {
	dllUpdateObjectBufferATI( buffer, offset, size, pointer, preserve );
	QGL_CHECK_GL( "glUpdateObjectBufferATI" );
}

static void QGLAPI qglCheckedVariantArrayObjectATI( GLuint id, GLenum type, GLsizei stride, GLuint buffer, GLuint offset ) {
	dllVariantArrayObjectATI( id, type, stride, buffer, offset );
	QGL_CHECK_GL( "glVariantArrayObjectATI" );
}

static void QGLAPI qglCheckedVertexArrayRangeNV( GLsizei length, const GLvoid *pointer ) {
	dllVertexArrayRangeNV( length, pointer );
	QGL_CHECK_GL( "glVertexArrayRangeNV" );
}

static void QGLAPI qglCheckedVertexAttrib1dARB( GLuint index, GLdouble x ) {
	dllVertexAttrib1dARB( index, x );
	QGL_CHECK_GL( "glVertexAttrib1dARB" );
}

static void QGLAPI qglCheckedVertexAttrib1dvARB( GLuint index, const GLdouble *v ) {
	dllVertexAttrib1dvARB( index, v );
	QGL_CHECK_GL( "glVertexAttrib1dvARB" );
}

static void QGLAPI qglCheckedVertexAttrib1fARB( GLuint index, GLfloat x ) {
	dllVertexAttrib1fARB( index, x );
	QGL_CHECK_GL( "glVertexAttrib1fARB" );
}

static void QGLAPI qglCheckedVertexAttrib1fvARB( GLuint index, const GLfloat *v ) {
	dllVertexAttrib1fvARB( index, v );
	QGL_CHECK_GL( "glVertexAttrib1fvARB" );
}

static void QGLAPI qglCheckedVertexAttrib1sARB( GLuint index, GLshort x ) {
	dllVertexAttrib1sARB( index, x );
	QGL_CHECK_GL( "glVertexAttrib1sARB" );
}

static void QGLAPI qglCheckedVertexAttrib1svARB( GLuint index, const GLshort *v ) {
	dllVertexAttrib1svARB( index, v );
	QGL_CHECK_GL( "glVertexAttrib1svARB" );
}

static void QGLAPI qglCheckedVertexAttrib2dARB( GLuint index, GLdouble x, GLdouble y ) {
	dllVertexAttrib2dARB( index, x, y );
	QGL_CHECK_GL( "glVertexAttrib2dARB" );
}

static void QGLAPI qglCheckedVertexAttrib2dvARB( GLuint index, const GLdouble *v ) {
	dllVertexAttrib2dvARB( index, v );
	QGL_CHECK_GL( "glVertexAttrib2dvARB" );
}

static void QGLAPI qglCheckedVertexAttrib2fARB( GLuint index, GLfloat x, GLfloat y ) {
	dllVertexAttrib2fARB( index, x, y );
	QGL_CHECK_GL( "glVertexAttrib2fARB" );
}

static void QGLAPI qglCheckedVertexAttrib2fvARB( GLuint index, const GLfloat *v ) {
	dllVertexAttrib2fvARB( index, v );
	QGL_CHECK_GL( "glVertexAttrib2fvARB" );
}

static void QGLAPI qglCheckedVertexAttrib2sARB( GLuint index, GLshort x, GLshort y ) {
	dllVertexAttrib2sARB( index, x, y );
	QGL_CHECK_GL( "glVertexAttrib2sARB" );
}

static void QGLAPI qglCheckedVertexAttrib2svARB( GLuint index, const GLshort *v ) {
	dllVertexAttrib2svARB( index, v );
	QGL_CHECK_GL( "glVertexAttrib2svARB" );
}

static void QGLAPI qglCheckedVertexAttrib3dARB( GLuint index, GLdouble x, GLdouble y, GLdouble z ) {
	dllVertexAttrib3dARB( index, x, y, z );
	QGL_CHECK_GL( "glVertexAttrib3dARB" );
}

static void QGLAPI qglCheckedVertexAttrib3dvARB( GLuint index, const GLdouble *v ) {
	dllVertexAttrib3dvARB( index, v );
	QGL_CHECK_GL( "glVertexAttrib3dvARB" );
}

static void QGLAPI qglCheckedVertexAttrib3fARB( GLuint index, GLfloat x, GLfloat y, GLfloat z ) {
	dllVertexAttrib3fARB( index, x, y, z );
	QGL_CHECK_GL( "glVertexAttrib3fARB" );
}

static void QGLAPI qglCheckedVertexAttrib3fvARB( GLuint index, const GLfloat *v ) {
	dllVertexAttrib3fvARB( index, v );
	QGL_CHECK_GL( "glVertexAttrib3fvARB" );
}

static void QGLAPI qglCheckedVertexAttrib3sARB( GLuint index, GLshort x, GLshort y, GLshort z ) {
	dllVertexAttrib3sARB( index, x, y, z );
	QGL_CHECK_GL( "glVertexAttrib3sARB" );
}

static void QGLAPI qglCheckedVertexAttrib3svARB( GLuint index, const GLshort *v ) {
	dllVertexAttrib3svARB( index, v );
	QGL_CHECK_GL( "glVertexAttrib3svARB" );
}

static void QGLAPI qglCheckedVertexAttrib4NbvARB( GLuint index, const GLbyte *v ) {
	dllVertexAttrib4NbvARB( index, v );
	QGL_CHECK_GL( "glVertexAttrib4NbvARB" );
}

static void QGLAPI qglCheckedVertexAttrib4NivARB( GLuint index, const GLint *v ) {
	dllVertexAttrib4NivARB( index, v );
	QGL_CHECK_GL( "glVertexAttrib4NivARB" );
}

static void QGLAPI qglCheckedVertexAttrib4NsvARB( GLuint index, const GLshort *v ) {
	dllVertexAttrib4NsvARB( index, v );
	QGL_CHECK_GL( "glVertexAttrib4NsvARB" );
}

static void QGLAPI qglCheckedVertexAttrib4NubARB( GLuint index, GLubyte x, GLubyte y, GLubyte z, GLubyte w ) {
	dllVertexAttrib4NubARB( index, x, y, z, w );
	QGL_CHECK_GL( "glVertexAttrib4NubARB" );
}

static void QGLAPI qglCheckedVertexAttrib4NubvARB( GLuint index, const GLubyte *v ) {
	dllVertexAttrib4NubvARB( index, v );
	QGL_CHECK_GL( "glVertexAttrib4NubvARB" );
}

static void QGLAPI qglCheckedVertexAttrib4NuivARB( GLuint index, const GLuint *v ) {
	dllVertexAttrib4NuivARB( index, v );
	QGL_CHECK_GL( "glVertexAttrib4NuivARB" );
}

static void QGLAPI qglCheckedVertexAttrib4NusvARB( GLuint index, const GLushort *v ) {
	dllVertexAttrib4NusvARB( index, v );
	QGL_CHECK_GL( "glVertexAttrib4NusvARB" );
}

static void QGLAPI qglCheckedVertexAttrib4bvARB( GLuint index, const GLbyte *v ) {
	dllVertexAttrib4bvARB( index, v );
	QGL_CHECK_GL( "glVertexAttrib4bvARB" );
}

static void QGLAPI qglCheckedVertexAttrib4dARB( GLuint index, GLdouble x, GLdouble y, GLdouble z, GLdouble w ) {
	dllVertexAttrib4dARB( index, x, y, z, w );
	QGL_CHECK_GL( "glVertexAttrib4dARB" );
}

static void QGLAPI qglCheckedVertexAttrib4dvARB( GLuint index, const GLdouble *v ) {
	dllVertexAttrib4dvARB( index, v );
	QGL_CHECK_GL( "glVertexAttrib4dvARB" );
}

static void QGLAPI qglCheckedVertexAttrib4fARB( GLuint index, GLfloat x, GLfloat y, GLfloat z, GLfloat w ) {
	dllVertexAttrib4fARB( index, x, y, z, w );
	QGL_CHECK_GL( "glVertexAttrib4fARB" );
}

static void QGLAPI qglCheckedVertexAttrib4fvARB( GLuint index, const GLfloat *v ) {
	dllVertexAttrib4fvARB( index, v );
	QGL_CHECK_GL( "glVertexAttrib4fvARB" );
}

static void QGLAPI qglCheckedVertexAttrib4ivARB( GLuint index, const GLint *v ) {
	dllVertexAttrib4ivARB( index, v );
	QGL_CHECK_GL( "glVertexAttrib4ivARB" );
}

static void QGLAPI qglCheckedVertexAttrib4sARB( GLuint index, GLshort x, GLshort y, GLshort z, GLshort w ) {
	dllVertexAttrib4sARB( index, x, y, z, w );
	QGL_CHECK_GL( "glVertexAttrib4sARB" );
}

static void QGLAPI qglCheckedVertexAttrib4svARB( GLuint index, const GLshort *v ) {
	dllVertexAttrib4svARB( index, v );
	QGL_CHECK_GL( "glVertexAttrib4svARB" );
}

static void QGLAPI qglCheckedVertexAttrib4ubvARB( GLuint index, const GLubyte *v ) {
	dllVertexAttrib4ubvARB( index, v );
	QGL_CHECK_GL( "glVertexAttrib4ubvARB" );
}

static void QGLAPI qglCheckedVertexAttrib4uivARB( GLuint index, const GLuint *v ) {
	dllVertexAttrib4uivARB( index, v );
	QGL_CHECK_GL( "glVertexAttrib4uivARB" );
}

static void QGLAPI qglCheckedVertexAttrib4usvARB( GLuint index, const GLushort *v ) {
	dllVertexAttrib4usvARB( index, v );
	QGL_CHECK_GL( "glVertexAttrib4usvARB" );
}

static void QGLAPI qglCheckedVertexAttribPointerARB( GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const GLvoid *pointer ) {
	dllVertexAttribPointerARB( index, size, type, normalized, stride, pointer );
	QGL_CHECK_GL( "glVertexAttribPointerARB" );
}

static void * WINAPI qwglCheckedAllocateMemoryNV( int size, float readfreq, float writefreq, float priority ) {
	void *result = dllwglAllocateMemoryNV( size, readfreq, writefreq, priority );
	QGL_CHECK_WGL( "wglAllocateMemoryNV" );
	return result;
}

static void WINAPI qwglCheckedFreeMemoryNV( void *pointer ) {
	dllwglFreeMemoryNV( pointer );
	QGL_CHECK_WGL( "wglFreeMemoryNV" );
}

static BOOL WINAPI qwglCheckedSwapIntervalEXT( int interval ) {
	BOOL result = dllwglSwapIntervalEXT( interval );
	QGL_CHECK_WGL( "wglSwapIntervalEXT" );
	return result;
}

static void QGLAPI qglCheckedMultiTexCoord2fARB( GLenum target, GLfloat s, GLfloat t ) {
	dllMultiTexCoord2fARB( target, s, t );
	QGL_CHECK_GL( "glMultiTexCoord2fARB" );
}

static const char * WINAPI qwglCheckedGetExtensionsStringEXT( void ) {
	const char *result = dllwglGetExtensionsStringEXT();
	QGL_CHECK_WGL( "wglGetExtensionsStringEXT" );
	return result;
}

static BOOL WINAPI qwglCheckedGetPixelFormatAttribivARB( HDC hdc, int iPixelFormat, int iLayerPlane, UINT nAttributes, const int *piAttributes, int *piValues ) {
	BOOL result = dllwglGetPixelFormatAttribivARB( hdc, iPixelFormat, iLayerPlane, nAttributes, piAttributes, piValues );
	QGL_CHECK_WGL( "wglGetPixelFormatAttribivARB" );
	return result;
}

static BOOL WINAPI qwglCheckedGetPixelFormatAttribfvARB( HDC hdc, int iPixelFormat, int iLayerPlane, UINT nAttributes, const int *piAttributes, FLOAT *pfValues ) {
	BOOL result = dllwglGetPixelFormatAttribfvARB( hdc, iPixelFormat, iLayerPlane, nAttributes, piAttributes, pfValues );
	QGL_CHECK_WGL( "wglGetPixelFormatAttribfvARB" );
	return result;
}

static BOOL WINAPI qwglCheckedChoosePixelFormatARB( HDC hdc, const int *piAttribIList, const FLOAT *pfAttribFList, UINT nMaxFormats, int *piFormats, UINT *nNumFormats ) {
	BOOL result = dllwglChoosePixelFormatARB( hdc, piAttribIList, pfAttribFList, nMaxFormats, piFormats, nNumFormats );
	QGL_CHECK_WGL( "wglChoosePixelFormatARB" );
	return result;
}

static HPBUFFERARB WINAPI qwglCheckedCreatePbufferARB( HDC hdc, int iPixelFormat, int iWidth, int iHeight, const int *piAttribList ) {
	HPBUFFERARB result = dllwglCreatePbufferARB( hdc, iPixelFormat, iWidth, iHeight, piAttribList );
	QGL_CHECK_WGL( "wglCreatePbufferARB" );
	return result;
}

static HDC WINAPI qwglCheckedGetPbufferDCARB( HPBUFFERARB hPbuffer ) {
	HDC result = dllwglGetPbufferDCARB( hPbuffer );
	QGL_CHECK_WGL( "wglGetPbufferDCARB" );
	return result;
}

static int WINAPI qwglCheckedReleasePbufferDCARB( HPBUFFERARB hPbuffer, HDC hDC ) {
	int result = dllwglReleasePbufferDCARB( hPbuffer, hDC );
	QGL_CHECK_WGL( "wglReleasePbufferDCARB" );
	return result;
}

static BOOL WINAPI qwglCheckedDestroyPbufferARB( HPBUFFERARB hPbuffer ) {
	BOOL result = dllwglDestroyPbufferARB( hPbuffer );
	QGL_CHECK_WGL( "wglDestroyPbufferARB" );
	return result;
}

static BOOL WINAPI qwglCheckedQueryPbufferARB( HPBUFFERARB hPbuffer, int iAttribute, int *piValue ) {
	BOOL result = dllwglQueryPbufferARB( hPbuffer, iAttribute, piValue );
	QGL_CHECK_WGL( "wglQueryPbufferARB" );
	return result;
}

static BOOL WINAPI qwglCheckedBindTexImageARB( HPBUFFERARB hPbuffer, int iBuffer ) {
	BOOL result = dllwglBindTexImageARB( hPbuffer, iBuffer );
	QGL_CHECK_WGL( "wglBindTexImageARB" );
	return result;
}

static BOOL WINAPI qwglCheckedReleaseTexImageARB( HPBUFFERARB hPbuffer, int iBuffer ) {
	BOOL result = dllwglReleaseTexImageARB( hPbuffer, iBuffer );
	QGL_CHECK_WGL( "wglReleaseTexImageARB" );
	return result;
}

static BOOL WINAPI qwglCheckedSetPbufferAttribARB( HPBUFFERARB hPbuffer, const int *piAttribList ) {
	BOOL result = dllwglSetPbufferAttribARB( hPbuffer, piAttribList );
	QGL_CHECK_WGL( "wglSetPbufferAttribARB" );
	return result;
}

static qboolean qgl_errorCheckingEnabled;
static qboolean qgl_drawProfilingEnabled;

void QGL_EnableErrorChecking( qboolean enable ) {
	if ( qgl_errorCheckingEnabled ) {
		if ( enable ) {
			return;
		}
	} else if ( !enable ) {
		return;
	}
	qgl_errorCheckingEnabled = enable;

	if ( enable ) {
		/* point them at the checking functions */
#define QGL_EXTRA_ARM_GL( n )   if ( qgl##n )  { qgl##n  = qglChecked##n;  }
#define QGL_EXTRA_ARM_WGL( n )  if ( qwgl##n ) { qwgl##n = qwglChecked##n; }
		QGL_LOG_EXT_ENTRIES( QGL_EXTRA_ARM_GL, QGL_EXTRA_ARM_WGL )
#define QGL_CORE_GL( n )    if ( qgl##n )  { qgl##n  = qglChecked##n;  }
#define QGL_CORE_WGL( n )   if ( qwgl##n ) { qwgl##n = qwglChecked##n; }
#include "../renderer/qgl_entries.h"
		QGL_LOG_TAIL_ENTRIES( QGL_EXTRA_ARM_GL, QGL_EXTRA_ARM_WGL )
#undef QGL_EXTRA_ARM_GL
#undef QGL_EXTRA_ARM_WGL
	} else {
		/* restore them */
#define QGL_EXTRA_RESTORE_GL( n )   qgl##n  = dll##n;
#define QGL_EXTRA_RESTORE_WGL( n )  qwgl##n = dllwgl##n;
		QGL_LOG_EXT_ENTRIES( QGL_EXTRA_RESTORE_GL, QGL_EXTRA_RESTORE_WGL )
#define QGL_CORE_GL( n )    qgl##n  = dll##n;
#define QGL_CORE_WGL( n )   qwgl##n = dllwgl##n;
#include "../renderer/qgl_entries.h"
		QGL_LOG_TAIL_ENTRIES( QGL_EXTRA_RESTORE_GL, QGL_EXTRA_RESTORE_WGL )
	}
}

/* the indexes QGL_ProfileDrawElements draws */
static unsigned short qgl_profileIndexes[0x180000];
/* the tr.frameCount of the last profiled draw and the number of profiled
   draws issued in that frame */
static int qgl_profileFrame;
static int qgl_profileDrawCount;

/*
=========================
QGL_ProfileDrawElements

   r_profileDrawElements 2..32 repeats each index list that many times in one
   draw.  A higher value draws that many triangles, repeating the list as often
   as it takes.  Any other value draws only the first 3 indexes.  After 350
   profiled draws in a frame, nothing more is drawn.
=========================
*/
static void QGLAPI QGL_ProfileDrawElements( GLenum mode, GLsizei count, GLenum type, const GLvoid *indices ) {
	int profile;
	int drawCount;
	int i;

	if ( backEnd.projection2D ) {
		dllDrawElements( mode, count, type, indices );
		return;
	}

	profile = r_profileDrawElements->integer;
	if ( profile < 2 || profile > 0x180000 ) {
		dllDrawElements( mode, 3, type, indices );
		backEnd.pc.c_totalIndexes += 3 - count;
		return;
	}

	if ( qgl_profileFrame != tr.frameCount ) {
		drawCount = 0;
		qgl_profileFrame = tr.frameCount;
	} else {
		drawCount = qgl_profileDrawCount;
	}
	qgl_profileDrawCount = ++drawCount;
	if ( drawCount > 350 ) {
		backEnd.pc.c_totalIndexes -= count;
		return;
	}

	if ( profile > 32 ) {
		int remaining = 3 * profile;
		int copied = 0;

		while ( count <= remaining ) {
			memcpy( &qgl_profileIndexes[copied], indices, count * 2 );
			remaining -= count;
			copied += count;
		}
		if ( remaining ) {
			memcpy( &qgl_profileIndexes[copied], indices, remaining * 2 );
		}
		dllDrawElements( mode, 3 * r_profileDrawElements->integer, type, qgl_profileIndexes );
		backEnd.pc.c_totalIndexes += 3 * r_profileDrawElements->integer - count;
	} else {
		for ( i = 0; i < r_profileDrawElements->integer; i++ ) {
			memcpy( &qgl_profileIndexes[i * count], indices, count * 2 );
		}
		dllDrawElements( mode, count * r_profileDrawElements->integer, type, qgl_profileIndexes );
		backEnd.pc.c_totalIndexes += count * ( r_profileDrawElements->integer - 1 );
	}
}

/*
================================
QGL_ProfileDrawElementArrayATI

   r_profileDrawElements 2 and up skips the draw, any other value draws only
   the first 3 indexes.
================================
*/
static void QGLAPI QGL_ProfileDrawElementArrayATI( GLenum mode, GLsizei count ) {
	if ( backEnd.projection2D ) {
		dllDrawElementArrayATI( mode, count );
		return;
	}

	if ( r_profileDrawElements->integer >= 2 ) {
		backEnd.pc.c_totalIndexes -= count;
	} else {
		dllDrawElementArrayATI( mode, 3 );
		backEnd.pc.c_totalIndexes += 3 - count;
	}
}

/*
=========================
QGL_EnableDrawProfiling
=========================
*/
void QGL_EnableDrawProfiling( qboolean enable ) {
	if ( ( qgl_drawProfilingEnabled && enable ) || ( !qgl_drawProfilingEnabled && !enable ) ) {
		return;
	}
	qgl_drawProfilingEnabled = enable;

	if ( enable ) {
		qglDrawElements         = QGL_ProfileDrawElements;
		qglDrawElementArrayATI  = QGL_ProfileDrawElementArrayATI;
	} else {
		qglDrawElements         = dllDrawElements;
		qglDrawElementArrayATI  = dllDrawElementArrayATI;
	}
}

/*
===========================================================================

gl.log wrappers.  QGL_EnableLogging points every non-NULL qgl pointer at the
matching log function below; each one writes its line to the gl.log and calls
the driver.  Most print only the entry point's name; the ones the renderer
leans on decode their arguments with the helpers that follow.

===========================================================================
*/

static char s_primString[1024];

static char s_capString[1024];

/*
=================
BooleanToString
=================
*/
static const char *BooleanToString( GLboolean b ) {
	if ( b == GL_FALSE ) {
		return "GL_FALSE";
	} else if ( b == GL_TRUE ) {
		return "GL_TRUE";
	}
	return "OUT OF RANGE FOR BOOLEAN";
}

static const char *FuncToString( GLenum f ) {
	switch ( f ) {
	case GL_ALWAYS:	return "GL_ALWAYS";
	case GL_NEVER:	return "GL_NEVER";
	case GL_LEQUAL:	return "GL_LEQUAL";
	case GL_LESS:	return "GL_LESS";
	case GL_EQUAL:	return "GL_EQUAL";
	case GL_GREATER:	return "GL_GREATER";
	case GL_GEQUAL:	return "GL_GEQUAL";
	case GL_NOTEQUAL:	return "GL_NOTEQUAL";
	default:		return "!!! UNKNOWN !!!";
	}
}

static const char *PrimToString( GLenum mode ) {
	if ( mode == 0x0004 ) {
		strcpy( s_primString, "GL_TRIANGLES" );
	} else if ( mode == 0x0005 ) {
		strcpy( s_primString, "GL_TRIANGLE_STRIP" );
	} else if ( mode == 0x0006 ) {
		strcpy( s_primString, "GL_TRIANGLE_FAN" );
	} else if ( mode == 0x0007 ) {
		strcpy( s_primString, "GL_QUADS" );
	} else if ( mode == 0x0008 ) {
		strcpy( s_primString, "GL_QUAD_STRIP" );
	} else if ( mode == 0x0009 ) {
		strcpy( s_primString, "GL_POLYGON" );
	} else if ( mode == 0x0000 ) {
		strcpy( s_primString, "GL_POINTS" );
	} else if ( mode == 0x0001 ) {
		strcpy( s_primString, "GL_LINES" );
	} else if ( mode == 0x0003 ) {
		strcpy( s_primString, "GL_LINE_STRIP" );
	} else if ( mode == 0x0002 ) {
		strcpy( s_primString, "GL_LINE_LOOP" );
	} else {
		sprintf( s_primString, "0x%x", mode );
	}
	return s_primString;
}

static const char *CapToString( GLenum cap ) {
	switch ( cap ) {
	case GL_TEXTURE_2D:	return "GL_TEXTURE_2D";
	case GL_TEXTURE_CUBE_MAP_ARB:	return "GL_TEXTURE_CUBE_MAP_ARB";
	case GL_BLEND:	return "GL_BLEND";
	case GL_DEPTH_TEST:	return "GL_DEPTH_TEST";
	case GL_CULL_FACE:	return "GL_CULL_FACE";
	case GL_CLIP_PLANE0:	return "GL_CLIP_PLANE0";
	case GL_COLOR_ARRAY:	return "GL_COLOR_ARRAY";
	case GL_TEXTURE_COORD_ARRAY:	return "GL_TEXTURE_COORD_ARRAY";
	case GL_VERTEX_ARRAY:	return "GL_VERTEX_ARRAY";
	case GL_NORMAL_ARRAY:	return "GL_NORMAL_ARRAY";
	case GL_ALPHA_TEST:	return "GL_ALPHA_TEST";
	case GL_STENCIL_TEST:	return "GL_STENCIL_TEST";
	case GL_VERTEX_ARRAY_RANGE_NV:	return "GL_VERTEX_ARRAY_RANGE_NV";
	case GL_VERTEX_ARRAY_RANGE_WITHOUT_FLUSH_NV:	return "GL_VERTEX_ARRAY_RANGE_WITHOUT_FLUSH_NV";
	case GL_LIGHTING:	return "GL_LIGHTING";
	case GL_LIGHT0:	return "GL_LIGHT0";
	case GL_LIGHT1:	return "GL_LIGHT1";
	case GL_LIGHT2:	return "GL_LIGHT2";
	case GL_LIGHT3:	return "GL_LIGHT3";
	case GL_LIGHT4:	return "GL_LIGHT4";
	case GL_LIGHT5:	return "GL_LIGHT5";
	case GL_LIGHT6:	return "GL_LIGHT6";
	case GL_LIGHT7:	return "GL_LIGHT7";
	case GL_POLYGON_OFFSET_FILL:	return "GL_POLYGON_OFFSET_FILL";
	case GL_FOG:	return "GL_FOG";
	case GL_TEXTURE_ENV:	return "GL_TEXTURE_ENV";
	case GL_TEXTURE_ENV_MODE:	return "GL_TEXTURE_ENV_MODE";
	case GL_COMBINE_ARB:	return "GL_COMBINE_ARB";
	case GL_COMBINE_RGB_ARB:	return "GL_COMBINE_RGB_ARB";
	case GL_RGB_SCALE_ARB:	return "GL_RGB_SCALE_ARB";
	case GL_SOURCE0_RGB_ARB:	return "GL_SOURCE0_RGB_ARB";
	case GL_SOURCE1_RGB_ARB:	return "GL_SOURCE1_RGB_ARB";
	case GL_SOURCE2_RGB_ARB:	return "GL_SOURCE2_RGB_ARB";
	case GL_OPERAND0_RGB_ARB:	return "GL_OPERAND0_RGB_ARB";
	case GL_OPERAND1_RGB_ARB:	return "GL_OPERAND1_RGB_ARB";
	case GL_OPERAND2_RGB_ARB:	return "GL_OPERAND2_RGB_ARB";
	case GL_COMBINE_ALPHA_ARB:	return "GL_COMBINE_ALPHA_ARB";
	case GL_ALPHA_SCALE:	return "GL_ALPHA_SCALE";
	case GL_SOURCE0_ALPHA_ARB:	return "GL_SOURCE0_ALPHA_ARB";
	case GL_SOURCE1_ALPHA_ARB:	return "GL_SOURCE1_ALPHA_ARB";
	case GL_SOURCE2_ALPHA_ARB:	return "GL_SOURCE2_ALPHA_ARB";
	case GL_OPERAND0_ALPHA_ARB:	return "GL_OPERAND0_ALPHA_ARB";
	case GL_OPERAND1_ALPHA_ARB:	return "GL_OPERAND1_ALPHA_ARB";
	case GL_OPERAND2_ALPHA_ARB:	return "GL_OPERAND2_ALPHA_ARB";
	case GL_TEXTURE:	return "GL_TEXTURE";
	case GL_CONSTANT_EXT:	return "GL_CONSTANT_EXT";
	case GL_PRIMARY_COLOR_EXT:	return "GL_PRIMARY_COLOR_EXT";
	case GL_PREVIOUS_EXT:	return "GL_PREVIOUS_EXT";
	case GL_SRC_COLOR:	return "GL_SRC_COLOR";
	case GL_ONE_MINUS_SRC_COLOR:	return "GL_ONE_MINUS_SRC_COLOR";
	case GL_SRC_ALPHA:	return "GL_SRC_ALPHA";
	case GL_ONE_MINUS_SRC_ALPHA:	return "GL_ONE_MINUS_SRC_ALPHA";
	case GL_REPLACE:	return "GL_REPLACE";
	case GL_MODULATE:	return "GL_MODULATE";
	case GL_ADD:	return "GL_ADD";
	case GL_ADD_SIGNED_EXT:	return "GL_ADD_SIGNED_EXT";
	case GL_INTERPOLATE_EXT:	return "GL_INTERPOLATE_EXT";
	case GL_DOT3_RGB_ARB:	return "GL_DOT3_RGB_ARB";
	case GL_DOT3_RGBA_ARB:	return "GL_DOT3_RGBA_ARB";
	case GL_FRONT_AND_BACK:	return "GL_FRONT_AND_BACK";
	case GL_FRONT:	return "GL_FRONT";
	case GL_BACK:	return "GL_BACK";
	case GL_POINT:	return "GL_POINT";
	case GL_LINE:	return "GL_LINE";
	case GL_FILL:	return "GL_FILL";
	case GL_NORMALIZE:	return "GL_NORMALIZE";
	case GL_RESCALE_NORMAL_EXT:	return "GL_RESCALE_NORMAL_EXT";
	case GL_VERTEX_PROGRAM_ARB:	return "GL_VERTEX_PROGRAM_ARB";
	case GL_FRAGMENT_SHADER_ATI:	return "GL_FRAGMENT_SHADER_ATI";
	case GL_ARRAY_BUFFER_ARB:	return "GL_ARRAY_BUFFER_ARB";
	case GL_ELEMENT_ARRAY_BUFFER_ARB:	return "GL_ELEMENT_ARRAY_BUFFER_ARB";
	case GL_STREAM_DRAW_ARB:	return "GL_STREAM_DRAW_ARB";
	case GL_STREAM_READ_ARB:	return "GL_STREAM_READ_ARB";
	case GL_STREAM_COPY_ARB:	return "GL_STREAM_COPY_ARB";
	case GL_STATIC_DRAW_ARB:	return "GL_STATIC_DRAW_ARB";
	case GL_STATIC_READ_ARB:	return "GL_STATIC_READ_ARB";
	case GL_STATIC_COPY_ARB:	return "GL_STATIC_COPY_ARB";
	case GL_DYNAMIC_DRAW_ARB:	return "GL_DYNAMIC_DRAW_ARB";
	case GL_DYNAMIC_READ_ARB:	return "GL_DYNAMIC_READ_ARB";
	case GL_DYNAMIC_COPY_ARB:	return "GL_DYNAMIC_COPY_ARB";
	case GL_READ_ONLY_ARB:	return "GL_READ_ONLY_ARB";
	case GL_WRITE_ONLY_ARB:	return "GL_WRITE_ONLY_ARB";
	case GL_READ_WRITE_ARB:	return "GL_READ_WRITE_ARB";
	default:
		sprintf( s_capString, "0x%x", cap );
		return s_capString;
	}
}

static const char *TypeToString( GLenum t ) {
	switch ( t ) {
	case GL_BYTE:	return "GL_BYTE";
	case GL_UNSIGNED_BYTE:	return "GL_UNSIGNED_BYTE";
	case GL_SHORT:	return "GL_SHORT";
	case GL_UNSIGNED_SHORT:	return "GL_UNSIGNED_SHORT";
	case GL_INT:	return "GL_INT";
	case GL_UNSIGNED_INT:	return "GL_UNSIGNED_INT";
	case GL_FLOAT:	return "GL_FLOAT";
	case GL_DOUBLE:	return "GL_DOUBLE";
	default:		return "!!! UNKNOWN !!!";
	}
}

static const char *PointerToString( const GLvoid *pointer ) {
	unsigned int p = (unsigned int)pointer;

	if ( (const char *)pointer >= (const char *)&tess &&
		 (const char *)pointer <  (const char *)&tess + sizeof( tess ) ) {
		return "TESS";
	}

	if ( glConfig.ARBVertexBufferObject ) {
		if ( p < 0x100000 ) {
			return va( "VBO_OFFSET(%i)", p );
		}
		return "MEM";
	}

	if ( !glConfig.NVVertexArrayRange ) {
		return "MEM";
	}
	if ( p >= (unsigned int)tr.staticVertexMemorySecondary.memory &&
		 p <  (unsigned int)tr.staticVertexMemorySecondary.memory + (unsigned int)tr.staticVertexMemorySecondary.limit ) {
		return "AGP_MEM";
	}
	if ( p >= (unsigned int)tr.staticVertexMemoryPrimary.memory &&
		 p <  (unsigned int)tr.staticVertexMemoryPrimary.memory + (unsigned int)tr.staticVertexMemoryPrimary.limit ) {
		return "VID_MEM";
	}
	return "MEM";
}

static void BlendToName( char *n, GLenum f ) {
	switch ( f ) {
	case GL_ONE:	strcpy( n, "GL_ONE" );					break;
	case GL_ZERO:	strcpy( n, "GL_ZERO" );					break;
	case GL_SRC_ALPHA:	strcpy( n, "GL_SRC_ALPHA" );			break;
	case GL_ONE_MINUS_SRC_ALPHA:	strcpy( n, "GL_ONE_MINUS_SRC_ALPHA" );	break;
	case GL_DST_COLOR:	strcpy( n, "GL_DST_COLOR" );			break;
	case GL_ONE_MINUS_DST_COLOR:	strcpy( n, "GL_ONE_MINUS_DST_COLOR" );	break;
	case GL_DST_ALPHA:	strcpy( n, "GL_DST_ALPHA" );			break;
	default:		sprintf( n, "0x%x", f );				break;
	}
}

static const char *FogParamToString( GLenum pname ) {
	switch ( pname ) {
	case GL_FOG_MODE:	return "GL_FOG_MODE";
	case GL_FOG_DENSITY:	return "GL_FOG_DENSITY";
	case GL_FOG_START:	return "GL_FOG_START";
	case GL_FOG_END:	return "GL_FOG_END";
	case GL_FOG_COLOR:	return "GL_FOG_COLOR";
	default:		return va( "0x%4x", pname );
	}
}

static void QGLAPI logAccum( GLenum op, GLfloat value ) {
	fprintf( glw_state.log_fp, "glAccum\n" );
	fflush( glw_state.log_fp );
	dllAccum( op, value );
}

static void QGLAPI logAlphaFunc( GLenum func, GLclampf ref ) {
	fprintf( glw_state.log_fp, "glAlphaFunc( %s, %f )\n", FuncToString( func ), ref );
	fflush( glw_state.log_fp );
	dllAlphaFunc( func, ref );
}

static GLboolean QGLAPI logAreTexturesResident( GLsizei n, const GLuint *textures, GLboolean *residences ) {
	fprintf( glw_state.log_fp, "glAreTexturesResident\n" );
	fflush( glw_state.log_fp );
	return dllAreTexturesResident( n, textures, residences );
}

static void QGLAPI logArrayElement( GLint i ) {
	fprintf( glw_state.log_fp, "glArrayElement\n" );
	fflush( glw_state.log_fp );
	dllArrayElement( i );
}

static void QGLAPI logBegin( GLenum mode ) {
	fprintf( glw_state.log_fp, "glBegin( %s )\n", PrimToString( mode ) );
	fflush( glw_state.log_fp );
	dllBegin( mode );
}

static void QGLAPI logBindTexture( GLenum target, GLuint texture ) {
	const char *image;
	const char *name;

	/* print the name of the image, or the number if there is none */
	image = texture ? (const char *)R_ImageForTexnum( (int)texture ) : NULL;
	name = image ? image : NULL;    /* image->imgName */
	if ( !name ) {
		name = va( "%u", texture );
	}

	if ( target == GL_TEXTURE_2D ) {
		fprintf( glw_state.log_fp, "glBindTexture( GL_TEXTURE_2D, %s )\n", name );
	} else if ( target == GL_TEXTURE_CUBE_MAP_ARB ) {
		fprintf( glw_state.log_fp, "glBindTexture( GL_TEXTURE_CUBE_MAP_ARB, %s )\n", name );
	} else {
		fprintf( glw_state.log_fp, "glBindTexture( 0x%x, %s )\n", target, name );
	}
	fflush( glw_state.log_fp );
	dllBindTexture( target, texture );
}

static void QGLAPI logBitmap( GLsizei width, GLsizei height, GLfloat xorig, GLfloat yorig, GLfloat xmove, GLfloat ymove, const GLubyte *bitmap ) {
	fprintf( glw_state.log_fp, "glBitmap\n" );
	fflush( glw_state.log_fp );
	dllBitmap( width, height, xorig, yorig, xmove, ymove, bitmap );
}

static void QGLAPI logBlendFunc( GLenum sfactor, GLenum dfactor ) {
	char sf[128], df[128];

	BlendToName( sf, sfactor );
	BlendToName( df, dfactor );
	fprintf( glw_state.log_fp, "glBlendFunc( %s, %s )\n", sf, df );
	fflush( glw_state.log_fp );
	dllBlendFunc( sfactor, dfactor );
}

static void QGLAPI logCallList( GLuint list ) {
	fprintf( glw_state.log_fp, "glCallList( %u )\n", list );
	fflush( glw_state.log_fp );
	dllCallList( list );
}

static void QGLAPI logCallLists( GLsizei n, GLenum type, const GLvoid *lists ) {
	fprintf( glw_state.log_fp, "glCallLists\n" );
	fflush( glw_state.log_fp );
	dllCallLists( n, type, lists );
}

static void QGLAPI logClear( GLbitfield mask ) {
	fprintf( glw_state.log_fp, "glClear( 0x%x = ", mask );

	if ( mask & GL_COLOR_BUFFER_BIT ) {
		fprintf( glw_state.log_fp, "GL_COLOR_BUFFER_BIT " );
	}
	if ( mask & GL_DEPTH_BUFFER_BIT ) {
		fprintf( glw_state.log_fp, "GL_DEPTH_BUFFER_BIT " );
	}
	if ( mask & GL_STENCIL_BUFFER_BIT ) {
		fprintf( glw_state.log_fp, "GL_STENCIL_BUFFER_BIT " );
	}
	if ( mask & GL_ACCUM_BUFFER_BIT ) {
		fprintf( glw_state.log_fp, "GL_ACCUM_BUFFER_BIT " );
	}

	fprintf( glw_state.log_fp, ")\n" );
	fflush( glw_state.log_fp );
	dllClear( mask );
}

static void QGLAPI logClearAccum( GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha ) {
	fprintf( glw_state.log_fp, "glClearAccum\n" );
	fflush( glw_state.log_fp );
	dllClearAccum( red, green, blue, alpha );
}

static void QGLAPI logClearColor( GLclampf red, GLclampf green, GLclampf blue, GLclampf alpha ) {
	fprintf( glw_state.log_fp, "glClearColor\n" );
	fflush( glw_state.log_fp );
	dllClearColor( red, green, blue, alpha );
}

static void QGLAPI logClearDepth( GLclampd depth ) {
	fprintf( glw_state.log_fp, "glClearDepth( %f )\n", (float)( depth ) );
	fflush( glw_state.log_fp );
	dllClearDepth( depth );
}

static void QGLAPI logClearIndex( GLfloat c ) {
	fprintf( glw_state.log_fp, "glClearIndex\n" );
	fflush( glw_state.log_fp );
	dllClearIndex( c );
}

static void QGLAPI logClearStencil( GLint s ) {
	fprintf( glw_state.log_fp, "glClearStencil( %d )\n", s );
	fflush( glw_state.log_fp );
	dllClearStencil( s );
}

static void QGLAPI logClipPlane( GLenum plane, const GLdouble *equation ) {
	fprintf( glw_state.log_fp, "glClipPlane\n" );
	fflush( glw_state.log_fp );
	dllClipPlane( plane, equation );
}

static void QGLAPI logColor3b( GLbyte red, GLbyte green, GLbyte blue ) {
	fprintf( glw_state.log_fp, "glColor3b\n" );
	fflush( glw_state.log_fp );
	dllColor3b( red, green, blue );
}

static void QGLAPI logColor3bv( const GLbyte *v ) {
	fprintf( glw_state.log_fp, "glColor3bv\n" );
	fflush( glw_state.log_fp );
	dllColor3bv( v );
}

static void QGLAPI logColor3d( GLdouble red, GLdouble green, GLdouble blue ) {
	fprintf( glw_state.log_fp, "glColor3d\n" );
	fflush( glw_state.log_fp );
	dllColor3d( red, green, blue );
}

static void QGLAPI logColor3dv( const GLdouble *v ) {
	fprintf( glw_state.log_fp, "glColor3dv\n" );
	fflush( glw_state.log_fp );
	dllColor3dv( v );
}

static void QGLAPI logColor3f( GLfloat red, GLfloat green, GLfloat blue ) {
	fprintf( glw_state.log_fp, "glColor3f\n" );
	fflush( glw_state.log_fp );
	dllColor3f( red, green, blue );
}

static void QGLAPI logColor3fv( const GLfloat *v ) {
	fprintf( glw_state.log_fp, "glColor3fv\n" );
	fflush( glw_state.log_fp );
	dllColor3fv( v );
}

static void QGLAPI logColor3i( GLint red, GLint green, GLint blue ) {
	fprintf( glw_state.log_fp, "glColor3i\n" );
	fflush( glw_state.log_fp );
	dllColor3i( red, green, blue );
}

static void QGLAPI logColor3iv( const GLint *v ) {
	fprintf( glw_state.log_fp, "glColor3iv\n" );
	fflush( glw_state.log_fp );
	dllColor3iv( v );
}

static void QGLAPI logColor3s( GLshort red, GLshort green, GLshort blue ) {
	fprintf( glw_state.log_fp, "glColor3s\n" );
	fflush( glw_state.log_fp );
	dllColor3s( red, green, blue );
}

static void QGLAPI logColor3sv( const GLshort *v ) {
	fprintf( glw_state.log_fp, "glColor3sv\n" );
	fflush( glw_state.log_fp );
	dllColor3sv( v );
}

static void QGLAPI logColor3ub( GLubyte red, GLubyte green, GLubyte blue ) {
	fprintf( glw_state.log_fp, "glColor3ub\n" );
	fflush( glw_state.log_fp );
	dllColor3ub( red, green, blue );
}

static void QGLAPI logColor3ubv( const GLubyte *v ) {
	fprintf( glw_state.log_fp, "glColor3ubv\n" );
	fflush( glw_state.log_fp );
	dllColor3ubv( v );
}

static void QGLAPI logColor3ui( GLuint red, GLuint green, GLuint blue ) {
	fprintf( glw_state.log_fp, "glColor3ui\n" );
	fflush( glw_state.log_fp );
	dllColor3ui( red, green, blue );
}

static void QGLAPI logColor3uiv( const GLuint *v ) {
	fprintf( glw_state.log_fp, "glColor3uiv\n" );
	fflush( glw_state.log_fp );
	dllColor3uiv( v );
}

static void QGLAPI logColor3us( GLushort red, GLushort green, GLushort blue ) {
	fprintf( glw_state.log_fp, "glColor3us\n" );
	fflush( glw_state.log_fp );
	dllColor3us( red, green, blue );
}

static void QGLAPI logColor3usv( const GLushort *v ) {
	fprintf( glw_state.log_fp, "glColor3usv\n" );
	fflush( glw_state.log_fp );
	dllColor3usv( v );
}

static void QGLAPI logColor4b( GLbyte red, GLbyte green, GLbyte blue, GLbyte alpha ) {
	fprintf( glw_state.log_fp, "glColor4b\n" );
	fflush( glw_state.log_fp );
	dllColor4b( red, green, blue, alpha );
}

static void QGLAPI logColor4bv( const GLbyte *v ) {
	fprintf( glw_state.log_fp, "glColor4bv\n" );
	fflush( glw_state.log_fp );
	dllColor4bv( v );
}

static void QGLAPI logColor4d( GLdouble red, GLdouble green, GLdouble blue, GLdouble alpha ) {
	fprintf( glw_state.log_fp, "glColor4d\n" );
	fflush( glw_state.log_fp );
	dllColor4d( red, green, blue, alpha );
}

static void QGLAPI logColor4dv( const GLdouble *v ) {
	fprintf( glw_state.log_fp, "glColor4dv\n" );
	fflush( glw_state.log_fp );
	dllColor4dv( v );
}

static void QGLAPI logColor4f( GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha ) {
	fprintf( glw_state.log_fp, "glColor4f( %f,%f,%f,%f )\n", red, green, blue, alpha );
	fflush( glw_state.log_fp );
	dllColor4f( red, green, blue, alpha );
}

static void QGLAPI logColor4fv( const GLfloat *v ) {
	fprintf( glw_state.log_fp, "glColor4fv( %f,%f,%f,%f )\n", v[0], v[1], v[2], v[3] );
	fflush( glw_state.log_fp );
	dllColor4fv( v );
}

static void QGLAPI logColor4i( GLint red, GLint green, GLint blue, GLint alpha ) {
	fprintf( glw_state.log_fp, "glColor4i\n" );
	fflush( glw_state.log_fp );
	dllColor4i( red, green, blue, alpha );
}

static void QGLAPI logColor4iv( const GLint *v ) {
	fprintf( glw_state.log_fp, "glColor4iv\n" );
	fflush( glw_state.log_fp );
	dllColor4iv( v );
}

static void QGLAPI logColor4s( GLshort red, GLshort green, GLshort blue, GLshort alpha ) {
	fprintf( glw_state.log_fp, "glColor4s\n" );
	fflush( glw_state.log_fp );
	dllColor4s( red, green, blue, alpha );
}

static void QGLAPI logColor4sv( const GLshort *v ) {
	fprintf( glw_state.log_fp, "glColor4sv\n" );
	fflush( glw_state.log_fp );
	dllColor4sv( v );
}

static void QGLAPI logColor4ub( GLubyte red, GLubyte green, GLubyte blue, GLubyte alpha ) {
	fprintf( glw_state.log_fp, "glColor4ub\n" );
	fflush( glw_state.log_fp );
	dllColor4ub( red, green, blue, alpha );
}

static void QGLAPI logColor4ubv( const GLubyte *v ) {
	fprintf( glw_state.log_fp, "glColor4ubv\n" );
	fflush( glw_state.log_fp );
	dllColor4ubv( v );
}

static void QGLAPI logColor4ui( GLuint red, GLuint green, GLuint blue, GLuint alpha ) {
	fprintf( glw_state.log_fp, "glColor4ui\n" );
	fflush( glw_state.log_fp );
	dllColor4ui( red, green, blue, alpha );
}

static void QGLAPI logColor4uiv( const GLuint *v ) {
	fprintf( glw_state.log_fp, "glColor4uiv\n" );
	fflush( glw_state.log_fp );
	dllColor4uiv( v );
}

static void QGLAPI logColor4us( GLushort red, GLushort green, GLushort blue, GLushort alpha ) {
	fprintf( glw_state.log_fp, "glColor4us\n" );
	fflush( glw_state.log_fp );
	dllColor4us( red, green, blue, alpha );
}

static void QGLAPI logColor4usv( const GLushort *v ) {
	fprintf( glw_state.log_fp, "glColor4usv\n" );
	fflush( glw_state.log_fp );
	dllColor4usv( v );
}

static void QGLAPI logColorMask( GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha ) {
	fprintf( glw_state.log_fp, "glColorMask\n" );
	fflush( glw_state.log_fp );
	dllColorMask( red, green, blue, alpha );
}

static void QGLAPI logColorMaterial( GLenum face, GLenum mode ) {
	fprintf( glw_state.log_fp, "glColorMaterial\n" );
	fflush( glw_state.log_fp );
	dllColorMaterial( face, mode );
}

static void QGLAPI logColorPointer( GLint size, GLenum type, GLsizei stride, const GLvoid *pointer ) {
	const char *pointerName = PointerToString( pointer );

	fprintf( glw_state.log_fp, "glColorPointer( %d, %s, %d, %s )\n", size, TypeToString( type ), stride, pointerName );
	fflush( glw_state.log_fp );
	dllColorPointer( size, type, stride, pointer );
}

static void QGLAPI logCopyPixels( GLint x, GLint y, GLsizei width, GLsizei height, GLenum type ) {
	fprintf( glw_state.log_fp, "glCopyPixels\n" );
	fflush( glw_state.log_fp );
	dllCopyPixels( x, y, width, height, type );
}

static void QGLAPI logCopyTexImage1D( GLenum target, GLint level, GLenum internalFormat, GLint x, GLint y, GLsizei width, GLint border ) {
	fprintf( glw_state.log_fp, "glCopyTexImage1D\n" );
	fflush( glw_state.log_fp );
	dllCopyTexImage1D( target, level, internalFormat, x, y, width, border );
}

static void QGLAPI logCopyTexImage2D( GLenum target, GLint level, GLenum internalFormat, GLint x, GLint y, GLsizei width, GLsizei height, GLint border ) {
	fprintf( glw_state.log_fp, "glCopyTexImage2D\n" );
	fflush( glw_state.log_fp );
	dllCopyTexImage2D( target, level, internalFormat, x, y, width, height, border );
}

static void QGLAPI logCopyTexSubImage1D( GLenum target, GLint level, GLint xoffset, GLint x, GLint y, GLsizei width ) {
	fprintf( glw_state.log_fp, "glCopyTexSubImage1D\n" );
	fflush( glw_state.log_fp );
	dllCopyTexSubImage1D( target, level, xoffset, x, y, width );
}

static void QGLAPI logCopyTexSubImage2D( GLenum target, GLint level, GLint xoffset, GLint yoffset, GLint x, GLint y, GLsizei width, GLsizei height ) {
	fprintf( glw_state.log_fp, "glCopyTexSubImage2D\n" );
	fflush( glw_state.log_fp );
	dllCopyTexSubImage2D( target, level, xoffset, yoffset, x, y, width, height );
}

static void QGLAPI logCullFace( GLenum mode ) {
	fprintf( glw_state.log_fp, "glCullFace( %s )\n", ( mode == GL_FRONT ) ? "GL_FRONT" : "GL_BACK" );
	fflush( glw_state.log_fp );
	dllCullFace( mode );
}

static void QGLAPI logDeleteLists( GLuint list, GLsizei range ) {
	fprintf( glw_state.log_fp, "glDeleteLists\n" );
	fflush( glw_state.log_fp );
	dllDeleteLists( list, range );
}

static void QGLAPI logDeleteTextures( GLsizei n, const GLuint *textures ) {
	fprintf( glw_state.log_fp, "glDeleteTextures\n" );
	fflush( glw_state.log_fp );
	dllDeleteTextures( n, textures );
}

static void QGLAPI logDepthFunc( GLenum func ) {
	fprintf( glw_state.log_fp, "glDepthFunc( %s )\n", FuncToString( func ) );
	fflush( glw_state.log_fp );
	dllDepthFunc( func );
}

static void QGLAPI logDepthMask( GLboolean flag ) {
	fprintf( glw_state.log_fp, "glDepthMask( %s )\n", BooleanToString( flag ) );
	fflush( glw_state.log_fp );
	dllDepthMask( flag );
}

static void QGLAPI logDepthRange( GLclampd zNear, GLclampd zFar ) {
	fprintf( glw_state.log_fp, "glDepthRange( %f, %f )\n", (float)( zNear ), (float)( zFar ) );
	fflush( glw_state.log_fp );
	dllDepthRange( zNear, zFar );
}

static void QGLAPI logDisable( GLenum cap ) {
	fprintf( glw_state.log_fp, "glDisable( %s )\n", CapToString( cap ) );
	fflush( glw_state.log_fp );
	dllDisable( cap );
}

static void QGLAPI logDisableClientState( GLenum array ) {
	fprintf( glw_state.log_fp, "glDisableClientState( %s )\n", CapToString( array ) );
	fflush( glw_state.log_fp );
	dllDisableClientState( array );
}

static void QGLAPI logDrawArrays( GLenum mode, GLint first, GLsizei count ) {
	fprintf( glw_state.log_fp, "glDrawArrays\n" );
	fflush( glw_state.log_fp );
	dllDrawArrays( mode, first, count );
}

static void QGLAPI logDrawBuffer( GLenum mode ) {
	fprintf( glw_state.log_fp, "glDrawBuffer\n" );
	fflush( glw_state.log_fp );
	dllDrawBuffer( mode );
}

static void QGLAPI logDrawElements( GLenum mode, GLsizei count, GLenum type, const GLvoid *indices ) {
	const char *indicesName = PointerToString( indices );
	const char *typeName    = TypeToString( type );

	fprintf( glw_state.log_fp, "glDrawElements( %s, %d, %s, %s )\n", PrimToString( mode ), count, typeName, indicesName );
	fflush( glw_state.log_fp );
	dllDrawElements( mode, count, type, indices );
}

static void QGLAPI logDrawPixels( GLsizei width, GLsizei height, GLenum format, GLenum type, const GLvoid *pixels ) {
	fprintf( glw_state.log_fp, "glDrawPixels\n" );
	fflush( glw_state.log_fp );
	dllDrawPixels( width, height, format, type, pixels );
}

static void QGLAPI logEdgeFlag( GLboolean flag ) {
	fprintf( glw_state.log_fp, "glEdgeFlag\n" );
	fflush( glw_state.log_fp );
	dllEdgeFlag( flag );
}

static void QGLAPI logEdgeFlagPointer( GLsizei stride, const GLvoid *pointer ) {
	fprintf( glw_state.log_fp, "glEdgeFlagPointer\n" );
	fflush( glw_state.log_fp );
	dllEdgeFlagPointer( stride, pointer );
}

static void QGLAPI logEdgeFlagv( const GLboolean *flag ) {
	fprintf( glw_state.log_fp, "glEdgeFlagv\n" );
	fflush( glw_state.log_fp );
	dllEdgeFlagv( flag );
}

static void QGLAPI logEnable( GLenum cap ) {
	fprintf( glw_state.log_fp, "glEnable( %s )\n", CapToString( cap ) );
	fflush( glw_state.log_fp );
	dllEnable( cap );
}

static void QGLAPI logEnableClientState( GLenum array ) {
	fprintf( glw_state.log_fp, "glEnableClientState( %s )\n", CapToString( array ) );
	fflush( glw_state.log_fp );
	dllEnableClientState( array );
}

static void QGLAPI logEnd( void ) {
	fprintf( glw_state.log_fp, "glEnd\n" );
	fflush( glw_state.log_fp );
	dllEnd();
}

static void QGLAPI logEndList( void ) {
	fprintf( glw_state.log_fp, "glEndList\n" );
	fflush( glw_state.log_fp );
	dllEndList();
}

static void QGLAPI logEvalCoord1d( GLdouble u ) {
	fprintf( glw_state.log_fp, "glEvalCoord1d\n" );
	fflush( glw_state.log_fp );
	dllEvalCoord1d( u );
}

static void QGLAPI logEvalCoord1dv( const GLdouble *u ) {
	fprintf( glw_state.log_fp, "glEvalCoord1dv\n" );
	fflush( glw_state.log_fp );
	dllEvalCoord1dv( u );
}

static void QGLAPI logEvalCoord1f( GLfloat u ) {
	fprintf( glw_state.log_fp, "glEvalCoord1f\n" );
	fflush( glw_state.log_fp );
	dllEvalCoord1f( u );
}

static void QGLAPI logEvalCoord1fv( const GLfloat *u ) {
	fprintf( glw_state.log_fp, "glEvalCoord1fv\n" );
	fflush( glw_state.log_fp );
	dllEvalCoord1fv( u );
}

static void QGLAPI logEvalCoord2d( GLdouble u, GLdouble v ) {
	fprintf( glw_state.log_fp, "glEvalCoord2d\n" );
	fflush( glw_state.log_fp );
	dllEvalCoord2d( u, v );
}

static void QGLAPI logEvalCoord2dv( const GLdouble *u ) {
	fprintf( glw_state.log_fp, "glEvalCoord2dv\n" );
	fflush( glw_state.log_fp );
	dllEvalCoord2dv( u );
}

static void QGLAPI logEvalCoord2f( GLfloat u, GLfloat v ) {
	fprintf( glw_state.log_fp, "glEvalCoord2f\n" );
	fflush( glw_state.log_fp );
	dllEvalCoord2f( u, v );
}

static void QGLAPI logEvalCoord2fv( const GLfloat *u ) {
	fprintf( glw_state.log_fp, "glEvalCoord2fv\n" );
	fflush( glw_state.log_fp );
	dllEvalCoord2fv( u );
}

static void QGLAPI logEvalMesh1( GLenum mode, GLint i1, GLint i2 ) {
	fprintf( glw_state.log_fp, "glEvalMesh1\n" );
	fflush( glw_state.log_fp );
	dllEvalMesh1( mode, i1, i2 );
}

static void QGLAPI logEvalMesh2( GLenum mode, GLint i1, GLint i2, GLint j1, GLint j2 ) {
	fprintf( glw_state.log_fp, "glEvalMesh2\n" );
	fflush( glw_state.log_fp );
	dllEvalMesh2( mode, i1, i2, j1, j2 );
}

static void QGLAPI logEvalPoint1( GLint i ) {
	fprintf( glw_state.log_fp, "glEvalPoint1\n" );
	fflush( glw_state.log_fp );
	dllEvalPoint1( i );
}

static void QGLAPI logEvalPoint2( GLint i, GLint j ) {
	fprintf( glw_state.log_fp, "glEvalPoint2\n" );
	fflush( glw_state.log_fp );
	dllEvalPoint2( i, j );
}

static void QGLAPI logFeedbackBuffer( GLsizei size, GLenum type, GLfloat *buffer ) {
	fprintf( glw_state.log_fp, "glFeedbackBuffer\n" );
	fflush( glw_state.log_fp );
	dllFeedbackBuffer( size, type, buffer );
}

static void QGLAPI logFinish( void ) {
	fprintf( glw_state.log_fp, "glFinish\n" );
	fflush( glw_state.log_fp );
	dllFinish();
}

static void QGLAPI logFlush( void ) {
	fprintf( glw_state.log_fp, "glFlush\n" );
	fflush( glw_state.log_fp );
	dllFlush();
}

static void QGLAPI logFogf( GLenum pname, GLfloat param ) {
	fprintf( glw_state.log_fp, "glFogf( %s, %g )\n", FogParamToString( pname ), param );
	dllFogf( pname, param );
}

static void QGLAPI logFogfv( GLenum pname, const GLfloat *params ) {
	if ( pname == GL_FOG_COLOR ) {
		fprintf( glw_state.log_fp, "glFogfv( GL_FOG_COLOR, { %g, %g, %g, %g } )\n",
				 params[0], params[1], params[2], params[3] );
	} else {
		fprintf( glw_state.log_fp, "glFogfv( %s, %g )\n", FogParamToString( pname ), params[0] );
	}
	dllFogfv( pname, params );
}

static void QGLAPI logFogi( GLenum pname, GLint param ) {
	fprintf( glw_state.log_fp, "glFogi( %s, %i )\n", FogParamToString( pname ), param );
	dllFogi( pname, param );
}

static void QGLAPI logFogiv( GLenum pname, const GLint *params ) {
	fprintf( glw_state.log_fp, "glFogiv\n" );
	fflush( glw_state.log_fp );
	dllFogiv( pname, params );
}

static void QGLAPI logFrontFace( GLenum mode ) {
	fprintf( glw_state.log_fp, "glFrontFace\n" );
	fflush( glw_state.log_fp );
	dllFrontFace( mode );
}

static void QGLAPI logFrustum( GLdouble left, GLdouble right, GLdouble bottom, GLdouble top, GLdouble zNear, GLdouble zFar ) {
	fprintf( glw_state.log_fp, "glFrustum\n" );
	fflush( glw_state.log_fp );
	dllFrustum( left, right, bottom, top, zNear, zFar );
}

static GLuint QGLAPI logGenLists( GLsizei range ) {
	fprintf( glw_state.log_fp, "glGenLists\n" );
	fflush( glw_state.log_fp );
	return dllGenLists( range );
}

static void QGLAPI logGenTextures( GLsizei n, GLuint *textures ) {
	fprintf( glw_state.log_fp, "glGenTextures\n" );
	fflush( glw_state.log_fp );
	dllGenTextures( n, textures );
}

static void QGLAPI logGetBooleanv( GLenum pname, GLboolean *params ) {
	fprintf( glw_state.log_fp, "glGetBooleanv\n" );
	fflush( glw_state.log_fp );
	dllGetBooleanv( pname, params );
}

static void QGLAPI logGetClipPlane( GLenum plane, GLdouble *equation ) {
	fprintf( glw_state.log_fp, "glGetClipPlane\n" );
	fflush( glw_state.log_fp );
	dllGetClipPlane( plane, equation );
}

static void QGLAPI logGetDoublev( GLenum pname, GLdouble *params ) {
	fprintf( glw_state.log_fp, "glGetDoublev\n" );
	fflush( glw_state.log_fp );
	dllGetDoublev( pname, params );
}

static GLenum QGLAPI logGetError( void ) {
	fprintf( glw_state.log_fp, "glGetError\n" );
	fflush( glw_state.log_fp );
	return dllGetError();
}

static void QGLAPI logGetFloatv( GLenum pname, GLfloat *params ) {
	fprintf( glw_state.log_fp, "glGetFloatv\n" );
	fflush( glw_state.log_fp );
	dllGetFloatv( pname, params );
}

static void QGLAPI logGetIntegerv( GLenum pname, GLint *params ) {
	fprintf( glw_state.log_fp, "glGetIntegerv\n" );
	fflush( glw_state.log_fp );
	dllGetIntegerv( pname, params );
}

static void QGLAPI logGetLightfv( GLenum light, GLenum pname, GLfloat *params ) {
	fprintf( glw_state.log_fp, "glGetLightfv\n" );
	fflush( glw_state.log_fp );
	dllGetLightfv( light, pname, params );
}

static void QGLAPI logGetLightiv( GLenum light, GLenum pname, GLint *params ) {
	fprintf( glw_state.log_fp, "glGetLightiv\n" );
	fflush( glw_state.log_fp );
	dllGetLightiv( light, pname, params );
}

static void QGLAPI logGetMapdv( GLenum target, GLenum query, GLdouble *v ) {
	fprintf( glw_state.log_fp, "glGetMapdv\n" );
	fflush( glw_state.log_fp );
	dllGetMapdv( target, query, v );
}

static void QGLAPI logGetMapfv( GLenum target, GLenum query, GLfloat *v ) {
	fprintf( glw_state.log_fp, "glGetMapfv\n" );
	fflush( glw_state.log_fp );
	dllGetMapfv( target, query, v );
}

static void QGLAPI logGetMapiv( GLenum target, GLenum query, GLint *v ) {
	fprintf( glw_state.log_fp, "glGetMapiv\n" );
	fflush( glw_state.log_fp );
	dllGetMapiv( target, query, v );
}

static void QGLAPI logGetMaterialfv( GLenum face, GLenum pname, GLfloat *params ) {
	fprintf( glw_state.log_fp, "glGetMaterialfv\n" );
	fflush( glw_state.log_fp );
	dllGetMaterialfv( face, pname, params );
}

static void QGLAPI logGetMaterialiv( GLenum face, GLenum pname, GLint *params ) {
	fprintf( glw_state.log_fp, "glGetMaterialiv\n" );
	fflush( glw_state.log_fp );
	dllGetMaterialiv( face, pname, params );
}

static void QGLAPI logGetPixelMapfv( GLenum map, GLfloat *values ) {
	fprintf( glw_state.log_fp, "glGetPixelMapfv\n" );
	fflush( glw_state.log_fp );
	dllGetPixelMapfv( map, values );
}

static void QGLAPI logGetPixelMapuiv( GLenum map, GLuint *values ) {
	fprintf( glw_state.log_fp, "glGetPixelMapuiv\n" );
	fflush( glw_state.log_fp );
	dllGetPixelMapuiv( map, values );
}

static void QGLAPI logGetPixelMapusv( GLenum map, GLushort *values ) {
	fprintf( glw_state.log_fp, "glGetPixelMapusv\n" );
	fflush( glw_state.log_fp );
	dllGetPixelMapusv( map, values );
}

static void QGLAPI logGetPointerv( GLenum pname, GLvoid* *params ) {
	fprintf( glw_state.log_fp, "glGetPointerv\n" );
	fflush( glw_state.log_fp );
	dllGetPointerv( pname, params );
}

static void QGLAPI logGetPolygonStipple( GLubyte *mask ) {
	fprintf( glw_state.log_fp, "glGetPolygonStipple\n" );
	fflush( glw_state.log_fp );
	dllGetPolygonStipple( mask );
}

static const GLubyte *QGLAPI logGetString( GLenum name ) {
	fprintf( glw_state.log_fp, "glGetString\n" );
	fflush( glw_state.log_fp );
	return dllGetString( name );
}

static void QGLAPI logGetTexEnvfv( GLenum target, GLenum pname, GLfloat *params ) {
	fprintf( glw_state.log_fp, "glGetTexEnvfv\n" );
	fflush( glw_state.log_fp );
	dllGetTexEnvfv( target, pname, params );
}

static void QGLAPI logGetTexEnviv( GLenum target, GLenum pname, GLint *params ) {
	fprintf( glw_state.log_fp, "glGetTexEnviv\n" );
	fflush( glw_state.log_fp );
	dllGetTexEnviv( target, pname, params );
}

static void QGLAPI logGetTexGendv( GLenum coord, GLenum pname, GLdouble *params ) {
	fprintf( glw_state.log_fp, "glGetTexGendv\n" );
	fflush( glw_state.log_fp );
	dllGetTexGendv( coord, pname, params );
}

static void QGLAPI logGetTexGenfv( GLenum coord, GLenum pname, GLfloat *params ) {
	fprintf( glw_state.log_fp, "glGetTexGenfv\n" );
	fflush( glw_state.log_fp );
	dllGetTexGenfv( coord, pname, params );
}

static void QGLAPI logGetTexGeniv( GLenum coord, GLenum pname, GLint *params ) {
	fprintf( glw_state.log_fp, "glGetTexGeniv\n" );
	fflush( glw_state.log_fp );
	dllGetTexGeniv( coord, pname, params );
}

static void QGLAPI logGetTexImage( GLenum target, GLint level, GLenum format, GLenum type, GLvoid *pixels ) {
	fprintf( glw_state.log_fp, "glGetTexImage\n" );
	fflush( glw_state.log_fp );
	dllGetTexImage( target, level, format, type, pixels );
}

static void QGLAPI logGetTexLevelParameterfv( GLenum target, GLint level, GLenum pname, GLfloat *params ) {
	fprintf( glw_state.log_fp, "glGetTexLevelParameterfv\n" );
	fflush( glw_state.log_fp );
	dllGetTexLevelParameterfv( target, level, pname, params );
}

static void QGLAPI logGetTexLevelParameteriv( GLenum target, GLint level, GLenum pname, GLint *params ) {
	fprintf( glw_state.log_fp, "glGetTexLevelParameteriv\n" );
	fflush( glw_state.log_fp );
	dllGetTexLevelParameteriv( target, level, pname, params );
}

static void QGLAPI logGetTexParameterfv( GLenum target, GLenum pname, GLfloat *params ) {
	fprintf( glw_state.log_fp, "glGetTexParameterfv\n" );
	fflush( glw_state.log_fp );
	dllGetTexParameterfv( target, pname, params );
}

static void QGLAPI logGetTexParameteriv( GLenum target, GLenum pname, GLint *params ) {
	fprintf( glw_state.log_fp, "glGetTexParameteriv\n" );
	fflush( glw_state.log_fp );
	dllGetTexParameteriv( target, pname, params );
}

static void QGLAPI logHint( GLenum target, GLenum mode ) {
	fprintf( glw_state.log_fp, "glHint( 0x%x, 0x%x )\n", target, mode );
	fflush( glw_state.log_fp );
	dllHint( target, mode );
}

static void QGLAPI logIndexMask( GLuint mask ) {
	fprintf( glw_state.log_fp, "glIndexMask\n" );
	fflush( glw_state.log_fp );
	dllIndexMask( mask );
}

static void QGLAPI logIndexPointer( GLenum type, GLsizei stride, const GLvoid *pointer ) {
	fprintf( glw_state.log_fp, "glIndexPointer\n" );
	fflush( glw_state.log_fp );
	dllIndexPointer( type, stride, pointer );
}

static void QGLAPI logIndexd( GLdouble c ) {
	fprintf( glw_state.log_fp, "glIndexd\n" );
	fflush( glw_state.log_fp );
	dllIndexd( c );
}

static void QGLAPI logIndexdv( const GLdouble *c ) {
	fprintf( glw_state.log_fp, "glIndexdv\n" );
	fflush( glw_state.log_fp );
	dllIndexdv( c );
}

static void QGLAPI logIndexf( GLfloat c ) {
	fprintf( glw_state.log_fp, "glIndexf\n" );
	fflush( glw_state.log_fp );
	dllIndexf( c );
}

static void QGLAPI logIndexfv( const GLfloat *c ) {
	fprintf( glw_state.log_fp, "glIndexfv\n" );
	fflush( glw_state.log_fp );
	dllIndexfv( c );
}

static void QGLAPI logIndexi( GLint c ) {
	fprintf( glw_state.log_fp, "glIndexi\n" );
	fflush( glw_state.log_fp );
	dllIndexi( c );
}

static void QGLAPI logIndexiv( const GLint *c ) {
	fprintf( glw_state.log_fp, "glIndexiv\n" );
	fflush( glw_state.log_fp );
	dllIndexiv( c );
}

static void QGLAPI logIndexs( GLshort c ) {
	fprintf( glw_state.log_fp, "glIndexs\n" );
	fflush( glw_state.log_fp );
	dllIndexs( c );
}

static void QGLAPI logIndexsv( const GLshort *c ) {
	fprintf( glw_state.log_fp, "glIndexsv\n" );
	fflush( glw_state.log_fp );
	dllIndexsv( c );
}

static void QGLAPI logIndexub( GLubyte c ) {
	fprintf( glw_state.log_fp, "glIndexub\n" );
	fflush( glw_state.log_fp );
	dllIndexub( c );
}

static void QGLAPI logIndexubv( const GLubyte *c ) {
	fprintf( glw_state.log_fp, "glIndexubv\n" );
	fflush( glw_state.log_fp );
	dllIndexubv( c );
}

static void QGLAPI logInitNames( void ) {
	fprintf( glw_state.log_fp, "glInitNames\n" );
	fflush( glw_state.log_fp );
	dllInitNames();
}

static void QGLAPI logInterleavedArrays( GLenum format, GLsizei stride, const GLvoid *pointer ) {
	fprintf( glw_state.log_fp, "glInterleavedArrays\n" );
	fflush( glw_state.log_fp );
	dllInterleavedArrays( format, stride, pointer );
}

static GLboolean QGLAPI logIsEnabled( GLenum cap ) {
	fprintf( glw_state.log_fp, "glIsEnabled\n" );
	fflush( glw_state.log_fp );
	return dllIsEnabled( cap );
}

static GLboolean QGLAPI logIsList( GLuint list ) {
	fprintf( glw_state.log_fp, "glIsList\n" );
	fflush( glw_state.log_fp );
	return dllIsList( list );
}

static GLboolean QGLAPI logIsTexture( GLuint texture ) {
	fprintf( glw_state.log_fp, "glIsTexture\n" );
	fflush( glw_state.log_fp );
	return dllIsTexture( texture );
}

static void QGLAPI logLightModelf( GLenum pname, GLfloat param ) {
	fprintf( glw_state.log_fp, "glLightModelf\n" );
	fflush( glw_state.log_fp );
	dllLightModelf( pname, param );
}

static void QGLAPI logLightModelfv( GLenum pname, const GLfloat *params ) {
	fprintf( glw_state.log_fp, "glLightModelfv\n" );
	fflush( glw_state.log_fp );
	dllLightModelfv( pname, params );
}

static void QGLAPI logLightModeli( GLenum pname, GLint param ) {
	fprintf( glw_state.log_fp, "glLightModeli\n" );
	fflush( glw_state.log_fp );
	dllLightModeli( pname, param );
}

static void QGLAPI logLightModeliv( GLenum pname, const GLint *params ) {
	fprintf( glw_state.log_fp, "glLightModeliv\n" );
	fflush( glw_state.log_fp );
	dllLightModeliv( pname, params );
}

static void QGLAPI logLightf( GLenum light, GLenum pname, GLfloat param ) {
	fprintf( glw_state.log_fp, "glLightf\n" );
	fflush( glw_state.log_fp );
	dllLightf( light, pname, param );
}

static void QGLAPI logLightfv( GLenum light, GLenum pname, const GLfloat *params ) {
	fprintf( glw_state.log_fp, "glLightfv\n" );
	fflush( glw_state.log_fp );
	dllLightfv( light, pname, params );
}

static void QGLAPI logLighti( GLenum light, GLenum pname, GLint param ) {
	fprintf( glw_state.log_fp, "glLighti\n" );
	fflush( glw_state.log_fp );
	dllLighti( light, pname, param );
}

static void QGLAPI logLightiv( GLenum light, GLenum pname, const GLint *params ) {
	fprintf( glw_state.log_fp, "glLightiv\n" );
	fflush( glw_state.log_fp );
	dllLightiv( light, pname, params );
}

static void QGLAPI logLineStipple( GLint factor, GLushort pattern ) {
	fprintf( glw_state.log_fp, "glLineStipple\n" );
	fflush( glw_state.log_fp );
	dllLineStipple( factor, pattern );
}

static void QGLAPI logLineWidth( GLfloat width ) {
	fprintf( glw_state.log_fp, "glLineWidth\n" );
	fflush( glw_state.log_fp );
	dllLineWidth( width );
}

static void QGLAPI logListBase( GLuint base ) {
	fprintf( glw_state.log_fp, "glListBase\n" );
	fflush( glw_state.log_fp );
	dllListBase( base );
}

static void QGLAPI logLoadIdentity( void ) {
	fprintf( glw_state.log_fp, "glLoadIdentity\n" );
	fflush( glw_state.log_fp );
	dllLoadIdentity();
}

static void QGLAPI logLoadMatrixd( const GLdouble *m ) {
	fprintf( glw_state.log_fp, "glLoadMatrixd\n" );
	fflush( glw_state.log_fp );
	dllLoadMatrixd( m );
}

static void QGLAPI logLoadMatrixf( const GLfloat *m ) {
	fprintf( glw_state.log_fp, "glLoadMatrixf\n" );
	fflush( glw_state.log_fp );
	dllLoadMatrixf( m );
}

static void QGLAPI logLoadName( GLuint name ) {
	fprintf( glw_state.log_fp, "glLoadName\n" );
	fflush( glw_state.log_fp );
	dllLoadName( name );
}

static void QGLAPI logLogicOp( GLenum opcode ) {
	fprintf( glw_state.log_fp, "glLogicOp\n" );
	fflush( glw_state.log_fp );
	dllLogicOp( opcode );
}

static void QGLAPI logMap1d( GLenum target, GLdouble u1, GLdouble u2, GLint stride, GLint order, const GLdouble *points ) {
	fprintf( glw_state.log_fp, "glMap1d\n" );
	fflush( glw_state.log_fp );
	dllMap1d( target, u1, u2, stride, order, points );
}

static void QGLAPI logMap1f( GLenum target, GLfloat u1, GLfloat u2, GLint stride, GLint order, const GLfloat *points ) {
	fprintf( glw_state.log_fp, "glMap1f\n" );
	fflush( glw_state.log_fp );
	dllMap1f( target, u1, u2, stride, order, points );
}

static void QGLAPI logMap2d( GLenum target, GLdouble u1, GLdouble u2, GLint ustride, GLint uorder, GLdouble v1, GLdouble v2, GLint vstride, GLint vorder, const GLdouble *points ) {
	fprintf( glw_state.log_fp, "glMap2d\n" );
	fflush( glw_state.log_fp );
	dllMap2d( target, u1, u2, ustride, uorder, v1, v2, vstride, vorder, points );
}

static void QGLAPI logMap2f( GLenum target, GLfloat u1, GLfloat u2, GLint ustride, GLint uorder, GLfloat v1, GLfloat v2, GLint vstride, GLint vorder, const GLfloat *points ) {
	fprintf( glw_state.log_fp, "glMap2f\n" );
	fflush( glw_state.log_fp );
	dllMap2f( target, u1, u2, ustride, uorder, v1, v2, vstride, vorder, points );
}

static void QGLAPI logMapGrid1d( GLint un, GLdouble u1, GLdouble u2 ) {
	fprintf( glw_state.log_fp, "glMapGrid1d\n" );
	fflush( glw_state.log_fp );
	dllMapGrid1d( un, u1, u2 );
}

static void QGLAPI logMapGrid1f( GLint un, GLfloat u1, GLfloat u2 ) {
	fprintf( glw_state.log_fp, "glMapGrid1f\n" );
	fflush( glw_state.log_fp );
	dllMapGrid1f( un, u1, u2 );
}

static void QGLAPI logMapGrid2d( GLint un, GLdouble u1, GLdouble u2, GLint vn, GLdouble v1, GLdouble v2 ) {
	fprintf( glw_state.log_fp, "glMapGrid2d\n" );
	fflush( glw_state.log_fp );
	dllMapGrid2d( un, u1, u2, vn, v1, v2 );
}

static void QGLAPI logMapGrid2f( GLint un, GLfloat u1, GLfloat u2, GLint vn, GLfloat v1, GLfloat v2 ) {
	fprintf( glw_state.log_fp, "glMapGrid2f\n" );
	fflush( glw_state.log_fp );
	dllMapGrid2f( un, u1, u2, vn, v1, v2 );
}

static void QGLAPI logMaterialf( GLenum face, GLenum pname, GLfloat param ) {
	fprintf( glw_state.log_fp, "glMaterialf\n" );
	fflush( glw_state.log_fp );
	dllMaterialf( face, pname, param );
}

static void QGLAPI logMaterialfv( GLenum face, GLenum pname, const GLfloat *params ) {
	fprintf( glw_state.log_fp, "glMaterialfv\n" );
	fflush( glw_state.log_fp );
	dllMaterialfv( face, pname, params );
}

static void QGLAPI logMateriali( GLenum face, GLenum pname, GLint param ) {
	fprintf( glw_state.log_fp, "glMateriali\n" );
	fflush( glw_state.log_fp );
	dllMateriali( face, pname, param );
}

static void QGLAPI logMaterialiv( GLenum face, GLenum pname, const GLint *params ) {
	fprintf( glw_state.log_fp, "glMaterialiv\n" );
	fflush( glw_state.log_fp );
	dllMaterialiv( face, pname, params );
}

static void QGLAPI logMatrixMode( GLenum mode ) {
	fprintf( glw_state.log_fp, "glMatrixMode\n" );
	fflush( glw_state.log_fp );
	dllMatrixMode( mode );
}

static void QGLAPI logMultMatrixd( const GLdouble *m ) {
	fprintf( glw_state.log_fp, "glMultMatrixd\n" );
	fflush( glw_state.log_fp );
	dllMultMatrixd( m );
}

static void QGLAPI logMultMatrixf( const GLfloat *m ) {
	fprintf( glw_state.log_fp, "glMultMatrixf\n" );
	fflush( glw_state.log_fp );
	dllMultMatrixf( m );
}

static void QGLAPI logNewList( GLuint list, GLenum mode ) {
	fprintf( glw_state.log_fp, "glNewList\n" );
	fflush( glw_state.log_fp );
	dllNewList( list, mode );
}

static void QGLAPI logNormal3b( GLbyte nx, GLbyte ny, GLbyte nz ) {
	fprintf( glw_state.log_fp, "glNormal3b\n" );
	fflush( glw_state.log_fp );
	dllNormal3b( nx, ny, nz );
}

static void QGLAPI logNormal3bv( const GLbyte *v ) {
	fprintf( glw_state.log_fp, "glNormal3bv\n" );
	fflush( glw_state.log_fp );
	dllNormal3bv( v );
}

static void QGLAPI logNormal3d( GLdouble nx, GLdouble ny, GLdouble nz ) {
	fprintf( glw_state.log_fp, "glNormal3d\n" );
	fflush( glw_state.log_fp );
	dllNormal3d( nx, ny, nz );
}

static void QGLAPI logNormal3dv( const GLdouble *v ) {
	fprintf( glw_state.log_fp, "glNormal3dv\n" );
	fflush( glw_state.log_fp );
	dllNormal3dv( v );
}

static void QGLAPI logNormal3f( GLfloat nx, GLfloat ny, GLfloat nz ) {
	fprintf( glw_state.log_fp, "glNormal3f\n" );
	fflush( glw_state.log_fp );
	dllNormal3f( nx, ny, nz );
}

static void QGLAPI logNormal3fv( const GLfloat *v ) {
	fprintf( glw_state.log_fp, "glNormal3fv\n" );
	fflush( glw_state.log_fp );
	dllNormal3fv( v );
}

static void QGLAPI logNormal3i( GLint nx, GLint ny, GLint nz ) {
	fprintf( glw_state.log_fp, "glNormal3i\n" );
	fflush( glw_state.log_fp );
	dllNormal3i( nx, ny, nz );
}

static void QGLAPI logNormal3iv( const GLint *v ) {
	fprintf( glw_state.log_fp, "glNormal3iv\n" );
	fflush( glw_state.log_fp );
	dllNormal3iv( v );
}

static void QGLAPI logNormal3s( GLshort nx, GLshort ny, GLshort nz ) {
	fprintf( glw_state.log_fp, "glNormal3s\n" );
	fflush( glw_state.log_fp );
	dllNormal3s( nx, ny, nz );
}

static void QGLAPI logNormal3sv( const GLshort *v ) {
	fprintf( glw_state.log_fp, "glNormal3sv\n" );
	fflush( glw_state.log_fp );
	dllNormal3sv( v );
}

static void QGLAPI logNormalPointer( GLenum type, GLsizei stride, const GLvoid *pointer ) {
	const char *pointerName = PointerToString( pointer );

	fprintf( glw_state.log_fp, "glNormalPointer( %s, %d, %s )\n", TypeToString( type ), stride, pointerName );
	fflush( glw_state.log_fp );
	dllNormalPointer( type, stride, pointer );
}

static void QGLAPI logOrtho( GLdouble left, GLdouble right, GLdouble bottom, GLdouble top, GLdouble zNear, GLdouble zFar ) {
	fprintf( glw_state.log_fp, "glOrtho\n" );
	fflush( glw_state.log_fp );
	dllOrtho( left, right, bottom, top, zNear, zFar );
}

static void QGLAPI logPassThrough( GLfloat token ) {
	fprintf( glw_state.log_fp, "glPassThrough\n" );
	fflush( glw_state.log_fp );
	dllPassThrough( token );
}

static void QGLAPI logPixelMapfv( GLenum map, GLsizei mapsize, const GLfloat *values ) {
	fprintf( glw_state.log_fp, "glPixelMapfv\n" );
	fflush( glw_state.log_fp );
	dllPixelMapfv( map, mapsize, values );
}

static void QGLAPI logPixelMapuiv( GLenum map, GLsizei mapsize, const GLuint *values ) {
	fprintf( glw_state.log_fp, "glPixelMapuiv\n" );
	fflush( glw_state.log_fp );
	dllPixelMapuiv( map, mapsize, values );
}

static void QGLAPI logPixelMapusv( GLenum map, GLsizei mapsize, const GLushort *values ) {
	fprintf( glw_state.log_fp, "glPixelMapusv\n" );
	fflush( glw_state.log_fp );
	dllPixelMapusv( map, mapsize, values );
}

static void QGLAPI logPixelStoref( GLenum pname, GLfloat param ) {
	fprintf( glw_state.log_fp, "glPixelStoref\n" );
	fflush( glw_state.log_fp );
	dllPixelStoref( pname, param );
}

static void QGLAPI logPixelStorei( GLenum pname, GLint param ) {
	fprintf( glw_state.log_fp, "glPixelStorei\n" );
	fflush( glw_state.log_fp );
	dllPixelStorei( pname, param );
}

static void QGLAPI logPixelTransferf( GLenum pname, GLfloat param ) {
	fprintf( glw_state.log_fp, "glPixelTransferf\n" );
	fflush( glw_state.log_fp );
	dllPixelTransferf( pname, param );
}

static void QGLAPI logPixelTransferi( GLenum pname, GLint param ) {
	fprintf( glw_state.log_fp, "glPixelTransferi\n" );
	fflush( glw_state.log_fp );
	dllPixelTransferi( pname, param );
}

static void QGLAPI logPixelZoom( GLfloat xfactor, GLfloat yfactor ) {
	fprintf( glw_state.log_fp, "glPixelZoom\n" );
	fflush( glw_state.log_fp );
	dllPixelZoom( xfactor, yfactor );
}

static void QGLAPI logPointSize( GLfloat size ) {
	fprintf( glw_state.log_fp, "glPointSize\n" );
	fflush( glw_state.log_fp );
	dllPointSize( size );
}

static void QGLAPI logPolygonMode( GLenum face, GLenum mode ) {
	char faceName[1024];

	/* CapToString reuses its buffer */
	strcpy( faceName, CapToString( face ) );
	fprintf( glw_state.log_fp, "glPolygonMode( %s, %s )\n", faceName, CapToString( mode ) );
	fflush( glw_state.log_fp );
	dllPolygonMode( face, mode );
}

static void QGLAPI logPolygonOffset( GLfloat factor, GLfloat units ) {
	fprintf( glw_state.log_fp, "glPolygonOffset\n" );
	fflush( glw_state.log_fp );
	dllPolygonOffset( factor, units );
}

static void QGLAPI logPolygonStipple( const GLubyte *mask ) {
	fprintf( glw_state.log_fp, "glPolygonStipple\n" );
	fflush( glw_state.log_fp );
	dllPolygonStipple( mask );
}

static void QGLAPI logPopAttrib( void ) {
	fprintf( glw_state.log_fp, "glPopAttrib\n" );
	fflush( glw_state.log_fp );
	dllPopAttrib();
}

static void QGLAPI logPopClientAttrib( void ) {
	fprintf( glw_state.log_fp, "glPopClientAttrib\n" );
	fflush( glw_state.log_fp );
	dllPopClientAttrib();
}

static void QGLAPI logPopMatrix( void ) {
	fprintf( glw_state.log_fp, "glPopMatrix\n" );
	fflush( glw_state.log_fp );
	dllPopMatrix();
}

static void QGLAPI logPopName( void ) {
	fprintf( glw_state.log_fp, "glPopName\n" );
	fflush( glw_state.log_fp );
	dllPopName();
}

static void QGLAPI logPrioritizeTextures( GLsizei n, const GLuint *textures, const GLclampf *priorities ) {
	fprintf( glw_state.log_fp, "glPrioritizeTextures\n" );
	fflush( glw_state.log_fp );
	dllPrioritizeTextures( n, textures, priorities );
}

static void QGLAPI logPushAttrib( GLbitfield mask ) {
	fprintf( glw_state.log_fp, "glPushAttrib\n" );
	fflush( glw_state.log_fp );
	dllPushAttrib( mask );
}

static void QGLAPI logPushClientAttrib( GLbitfield mask ) {
	fprintf( glw_state.log_fp, "glPushClientAttrib\n" );
	fflush( glw_state.log_fp );
	dllPushClientAttrib( mask );
}

static void QGLAPI logPushMatrix( void ) {
	fprintf( glw_state.log_fp, "glPushMatrix\n" );
	fflush( glw_state.log_fp );
	dllPushMatrix();
}

static void QGLAPI logPushName( GLuint name ) {
	fprintf( glw_state.log_fp, "glPushName\n" );
	fflush( glw_state.log_fp );
	dllPushName( name );
}

static void QGLAPI logRasterPos2d( GLdouble x, GLdouble y ) {
	fprintf( glw_state.log_fp, "glRasterPos2d\n" );
	fflush( glw_state.log_fp );
	dllRasterPos2d( x, y );
}

static void QGLAPI logRasterPos2dv( const GLdouble *v ) {
	fprintf( glw_state.log_fp, "glRasterPos2dv\n" );
	fflush( glw_state.log_fp );
	dllRasterPos2dv( v );
}

static void QGLAPI logRasterPos2f( GLfloat x, GLfloat y ) {
	fprintf( glw_state.log_fp, "glRasterPos2f\n" );
	fflush( glw_state.log_fp );
	dllRasterPos2f( x, y );
}

static void QGLAPI logRasterPos2fv( const GLfloat *v ) {
	fprintf( glw_state.log_fp, "glRasterPos2fv\n" );
	fflush( glw_state.log_fp );
	dllRasterPos2fv( v );
}

static void QGLAPI logRasterPos2i( GLint x, GLint y ) {
	fprintf( glw_state.log_fp, "glRasterPos2i\n" );
	fflush( glw_state.log_fp );
	dllRasterPos2i( x, y );
}

static void QGLAPI logRasterPos2iv( const GLint *v ) {
	fprintf( glw_state.log_fp, "glRasterPos2iv\n" );
	fflush( glw_state.log_fp );
	dllRasterPos2iv( v );
}

static void QGLAPI logRasterPos2s( GLshort x, GLshort y ) {
	fprintf( glw_state.log_fp, "glRasterPos2s\n" );
	fflush( glw_state.log_fp );
	dllRasterPos2s( x, y );
}

static void QGLAPI logRasterPos2sv( const GLshort *v ) {
	fprintf( glw_state.log_fp, "glRasterPos2sv\n" );
	fflush( glw_state.log_fp );
	dllRasterPos2sv( v );
}

static void QGLAPI logRasterPos3d( GLdouble x, GLdouble y, GLdouble z ) {
	fprintf( glw_state.log_fp, "glRasterPos3d\n" );
	fflush( glw_state.log_fp );
	dllRasterPos3d( x, y, z );
}

static void QGLAPI logRasterPos3dv( const GLdouble *v ) {
	fprintf( glw_state.log_fp, "glRasterPos3dv\n" );
	fflush( glw_state.log_fp );
	dllRasterPos3dv( v );
}

static void QGLAPI logRasterPos3f( GLfloat x, GLfloat y, GLfloat z ) {
	fprintf( glw_state.log_fp, "glRasterPos3f\n" );
	fflush( glw_state.log_fp );
	dllRasterPos3f( x, y, z );
}

static void QGLAPI logRasterPos3fv( const GLfloat *v ) {
	fprintf( glw_state.log_fp, "glRasterPos3fv\n" );
	fflush( glw_state.log_fp );
	dllRasterPos3fv( v );
}

static void QGLAPI logRasterPos3i( GLint x, GLint y, GLint z ) {
	fprintf( glw_state.log_fp, "glRasterPos3i\n" );
	fflush( glw_state.log_fp );
	dllRasterPos3i( x, y, z );
}

static void QGLAPI logRasterPos3iv( const GLint *v ) {
	fprintf( glw_state.log_fp, "glRasterPos3iv\n" );
	fflush( glw_state.log_fp );
	dllRasterPos3iv( v );
}

static void QGLAPI logRasterPos3s( GLshort x, GLshort y, GLshort z ) {
	fprintf( glw_state.log_fp, "glRasterPos3s\n" );
	fflush( glw_state.log_fp );
	dllRasterPos3s( x, y, z );
}

static void QGLAPI logRasterPos3sv( const GLshort *v ) {
	fprintf( glw_state.log_fp, "glRasterPos3sv\n" );
	fflush( glw_state.log_fp );
	dllRasterPos3sv( v );
}

static void QGLAPI logRasterPos4d( GLdouble x, GLdouble y, GLdouble z, GLdouble w ) {
	fprintf( glw_state.log_fp, "glRasterPos4d\n" );
	fflush( glw_state.log_fp );
	dllRasterPos4d( x, y, z, w );
}

static void QGLAPI logRasterPos4dv( const GLdouble *v ) {
	fprintf( glw_state.log_fp, "glRasterPos4dv\n" );
	fflush( glw_state.log_fp );
	dllRasterPos4dv( v );
}

static void QGLAPI logRasterPos4f( GLfloat x, GLfloat y, GLfloat z, GLfloat w ) {
	fprintf( glw_state.log_fp, "glRasterPos4f\n" );
	fflush( glw_state.log_fp );
	dllRasterPos4f( x, y, z, w );
}

static void QGLAPI logRasterPos4fv( const GLfloat *v ) {
	fprintf( glw_state.log_fp, "glRasterPos4fv\n" );
	fflush( glw_state.log_fp );
	dllRasterPos4fv( v );
}

static void QGLAPI logRasterPos4i( GLint x, GLint y, GLint z, GLint w ) {
	fprintf( glw_state.log_fp, "glRasterPos4i\n" );
	fflush( glw_state.log_fp );
	dllRasterPos4i( x, y, z, w );
}

static void QGLAPI logRasterPos4iv( const GLint *v ) {
	fprintf( glw_state.log_fp, "glRasterPos4iv\n" );
	fflush( glw_state.log_fp );
	dllRasterPos4iv( v );
}

static void QGLAPI logRasterPos4s( GLshort x, GLshort y, GLshort z, GLshort w ) {
	fprintf( glw_state.log_fp, "glRasterPos4s\n" );
	fflush( glw_state.log_fp );
	dllRasterPos4s( x, y, z, w );
}

static void QGLAPI logRasterPos4sv( const GLshort *v ) {
	fprintf( glw_state.log_fp, "glRasterPos4sv\n" );
	fflush( glw_state.log_fp );
	dllRasterPos4sv( v );
}

static void QGLAPI logReadBuffer( GLenum mode ) {
	fprintf( glw_state.log_fp, "glReadBuffer\n" );
	fflush( glw_state.log_fp );
	dllReadBuffer( mode );
}

static void QGLAPI logReadPixels( GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, GLvoid *pixels ) {
	fprintf( glw_state.log_fp, "glReadPixels\n" );
	fflush( glw_state.log_fp );
	dllReadPixels( x, y, width, height, format, type, pixels );
}

static void QGLAPI logRectd( GLdouble x1, GLdouble y1, GLdouble x2, GLdouble y2 ) {
	fprintf( glw_state.log_fp, "glRectd\n" );
	fflush( glw_state.log_fp );
	dllRectd( x1, y1, x2, y2 );
}

static void QGLAPI logRectdv( const GLdouble *v1, const GLdouble *v2 ) {
	fprintf( glw_state.log_fp, "glRectdv\n" );
	fflush( glw_state.log_fp );
	dllRectdv( v1, v2 );
}

static void QGLAPI logRectf( GLfloat x1, GLfloat y1, GLfloat x2, GLfloat y2 ) {
	fprintf( glw_state.log_fp, "glRectf\n" );
	fflush( glw_state.log_fp );
	dllRectf( x1, y1, x2, y2 );
}

static void QGLAPI logRectfv( const GLfloat *v1, const GLfloat *v2 ) {
	fprintf( glw_state.log_fp, "glRectfv\n" );
	fflush( glw_state.log_fp );
	dllRectfv( v1, v2 );
}

static void QGLAPI logRecti( GLint x1, GLint y1, GLint x2, GLint y2 ) {
	fprintf( glw_state.log_fp, "glRecti\n" );
	fflush( glw_state.log_fp );
	dllRecti( x1, y1, x2, y2 );
}

static void QGLAPI logRectiv( const GLint *v1, const GLint *v2 ) {
	fprintf( glw_state.log_fp, "glRectiv\n" );
	fflush( glw_state.log_fp );
	dllRectiv( v1, v2 );
}

static void QGLAPI logRects( GLshort x1, GLshort y1, GLshort x2, GLshort y2 ) {
	fprintf( glw_state.log_fp, "glRects\n" );
	fflush( glw_state.log_fp );
	dllRects( x1, y1, x2, y2 );
}

static void QGLAPI logRectsv( const GLshort *v1, const GLshort *v2 ) {
	fprintf( glw_state.log_fp, "glRectsv\n" );
	fflush( glw_state.log_fp );
	dllRectsv( v1, v2 );
}

static GLint QGLAPI logRenderMode( GLenum mode ) {
	fprintf( glw_state.log_fp, "glRenderMode\n" );
	fflush( glw_state.log_fp );
	return dllRenderMode( mode );
}

static void QGLAPI logRotated( GLdouble angle, GLdouble x, GLdouble y, GLdouble z ) {
	fprintf( glw_state.log_fp, "glRotated\n" );
	fflush( glw_state.log_fp );
	dllRotated( angle, x, y, z );
}

static void QGLAPI logRotatef( GLfloat angle, GLfloat x, GLfloat y, GLfloat z ) {
	fprintf( glw_state.log_fp, "glRotatef\n" );
	fflush( glw_state.log_fp );
	dllRotatef( angle, x, y, z );
}

static void QGLAPI logScaled( GLdouble x, GLdouble y, GLdouble z ) {
	fprintf( glw_state.log_fp, "glScaled\n" );
	fflush( glw_state.log_fp );
	dllScaled( x, y, z );
}

static void QGLAPI logScalef( GLfloat x, GLfloat y, GLfloat z ) {
	fprintf( glw_state.log_fp, "glScalef\n" );
	fflush( glw_state.log_fp );
	dllScalef( x, y, z );
}

static void QGLAPI logScissor( GLint x, GLint y, GLsizei width, GLsizei height ) {
	fprintf( glw_state.log_fp, "glScissor( %d, %d, %d, %d )\n", x, y, width, height );
	fflush( glw_state.log_fp );
	dllScissor( x, y, width, height );
}

static void QGLAPI logSelectBuffer( GLsizei size, GLuint *buffer ) {
	fprintf( glw_state.log_fp, "glSelectBuffer\n" );
	fflush( glw_state.log_fp );
	dllSelectBuffer( size, buffer );
}

static void QGLAPI logShadeModel( GLenum mode ) {
	fprintf( glw_state.log_fp, "glShadeModel\n" );
	fflush( glw_state.log_fp );
	dllShadeModel( mode );
}

static void QGLAPI logStencilFunc( GLenum func, GLint ref, GLuint mask ) {
	fprintf( glw_state.log_fp, "glStencilFunc\n" );
	fflush( glw_state.log_fp );
	dllStencilFunc( func, ref, mask );
}

static void QGLAPI logStencilMask( GLuint mask ) {
	fprintf( glw_state.log_fp, "glStencilMask\n" );
	fflush( glw_state.log_fp );
	dllStencilMask( mask );
}

static void QGLAPI logStencilOp( GLenum fail, GLenum zfail, GLenum zpass ) {
	fprintf( glw_state.log_fp, "glStencilOp\n" );
	fflush( glw_state.log_fp );
	dllStencilOp( fail, zfail, zpass );
}

static void QGLAPI logTexCoord1d( GLdouble s ) {
	fprintf( glw_state.log_fp, "glTexCoord1d\n" );
	fflush( glw_state.log_fp );
	dllTexCoord1d( s );
}

static void QGLAPI logTexCoord1dv( const GLdouble *v ) {
	fprintf( glw_state.log_fp, "glTexCoord1dv\n" );
	fflush( glw_state.log_fp );
	dllTexCoord1dv( v );
}

static void QGLAPI logTexCoord1f( GLfloat s ) {
	fprintf( glw_state.log_fp, "glTexCoord1f\n" );
	fflush( glw_state.log_fp );
	dllTexCoord1f( s );
}

static void QGLAPI logTexCoord1fv( const GLfloat *v ) {
	fprintf( glw_state.log_fp, "glTexCoord1fv\n" );
	fflush( glw_state.log_fp );
	dllTexCoord1fv( v );
}

static void QGLAPI logTexCoord1i( GLint s ) {
	fprintf( glw_state.log_fp, "glTexCoord1i\n" );
	fflush( glw_state.log_fp );
	dllTexCoord1i( s );
}

static void QGLAPI logTexCoord1iv( const GLint *v ) {
	fprintf( glw_state.log_fp, "glTexCoord1iv\n" );
	fflush( glw_state.log_fp );
	dllTexCoord1iv( v );
}

static void QGLAPI logTexCoord1s( GLshort s ) {
	fprintf( glw_state.log_fp, "glTexCoord1s\n" );
	fflush( glw_state.log_fp );
	dllTexCoord1s( s );
}

static void QGLAPI logTexCoord1sv( const GLshort *v ) {
	fprintf( glw_state.log_fp, "glTexCoord1sv\n" );
	fflush( glw_state.log_fp );
	dllTexCoord1sv( v );
}

static void QGLAPI logTexCoord2d( GLdouble s, GLdouble t ) {
	fprintf( glw_state.log_fp, "glTexCoord2d\n" );
	fflush( glw_state.log_fp );
	dllTexCoord2d( s, t );
}

static void QGLAPI logTexCoord2dv( const GLdouble *v ) {
	fprintf( glw_state.log_fp, "glTexCoord2dv\n" );
	fflush( glw_state.log_fp );
	dllTexCoord2dv( v );
}

static void QGLAPI logTexCoord2f( GLfloat s, GLfloat t ) {
	fprintf( glw_state.log_fp, "glTexCoord2f\n" );
	fflush( glw_state.log_fp );
	dllTexCoord2f( s, t );
}

static void QGLAPI logTexCoord2fv( const GLfloat *v ) {
	fprintf( glw_state.log_fp, "glTexCoord2fv\n" );
	fflush( glw_state.log_fp );
	dllTexCoord2fv( v );
}

static void QGLAPI logTexCoord2i( GLint s, GLint t ) {
	fprintf( glw_state.log_fp, "glTexCoord2i\n" );
	fflush( glw_state.log_fp );
	dllTexCoord2i( s, t );
}

static void QGLAPI logTexCoord2iv( const GLint *v ) {
	fprintf( glw_state.log_fp, "glTexCoord2iv\n" );
	fflush( glw_state.log_fp );
	dllTexCoord2iv( v );
}

static void QGLAPI logTexCoord2s( GLshort s, GLshort t ) {
	fprintf( glw_state.log_fp, "glTexCoord2s\n" );
	fflush( glw_state.log_fp );
	dllTexCoord2s( s, t );
}

static void QGLAPI logTexCoord2sv( const GLshort *v ) {
	fprintf( glw_state.log_fp, "glTexCoord2sv\n" );
	fflush( glw_state.log_fp );
	dllTexCoord2sv( v );
}

static void QGLAPI logTexCoord3d( GLdouble s, GLdouble t, GLdouble r ) {
	fprintf( glw_state.log_fp, "glTexCoord3d\n" );
	fflush( glw_state.log_fp );
	dllTexCoord3d( s, t, r );
}

static void QGLAPI logTexCoord3dv( const GLdouble *v ) {
	fprintf( glw_state.log_fp, "glTexCoord3dv\n" );
	fflush( glw_state.log_fp );
	dllTexCoord3dv( v );
}

static void QGLAPI logTexCoord3f( GLfloat s, GLfloat t, GLfloat r ) {
	fprintf( glw_state.log_fp, "glTexCoord3f\n" );
	fflush( glw_state.log_fp );
	dllTexCoord3f( s, t, r );
}

static void QGLAPI logTexCoord3fv( const GLfloat *v ) {
	fprintf( glw_state.log_fp, "glTexCoord3fv\n" );
	fflush( glw_state.log_fp );
	dllTexCoord3fv( v );
}

static void QGLAPI logTexCoord3i( GLint s, GLint t, GLint r ) {
	fprintf( glw_state.log_fp, "glTexCoord3i\n" );
	fflush( glw_state.log_fp );
	dllTexCoord3i( s, t, r );
}

static void QGLAPI logTexCoord3iv( const GLint *v ) {
	fprintf( glw_state.log_fp, "glTexCoord3iv\n" );
	fflush( glw_state.log_fp );
	dllTexCoord3iv( v );
}

static void QGLAPI logTexCoord3s( GLshort s, GLshort t, GLshort r ) {
	fprintf( glw_state.log_fp, "glTexCoord3s\n" );
	fflush( glw_state.log_fp );
	dllTexCoord3s( s, t, r );
}

static void QGLAPI logTexCoord3sv( const GLshort *v ) {
	fprintf( glw_state.log_fp, "glTexCoord3sv\n" );
	fflush( glw_state.log_fp );
	dllTexCoord3sv( v );
}

static void QGLAPI logTexCoord4d( GLdouble s, GLdouble t, GLdouble r, GLdouble q ) {
	fprintf( glw_state.log_fp, "glTexCoord4d\n" );
	fflush( glw_state.log_fp );
	dllTexCoord4d( s, t, r, q );
}

static void QGLAPI logTexCoord4dv( const GLdouble *v ) {
	fprintf( glw_state.log_fp, "glTexCoord4dv\n" );
	fflush( glw_state.log_fp );
	dllTexCoord4dv( v );
}

static void QGLAPI logTexCoord4f( GLfloat s, GLfloat t, GLfloat r, GLfloat q ) {
	fprintf( glw_state.log_fp, "glTexCoord4f\n" );
	fflush( glw_state.log_fp );
	dllTexCoord4f( s, t, r, q );
}

static void QGLAPI logTexCoord4fv( const GLfloat *v ) {
	fprintf( glw_state.log_fp, "glTexCoord4fv\n" );
	fflush( glw_state.log_fp );
	dllTexCoord4fv( v );
}

static void QGLAPI logTexCoord4i( GLint s, GLint t, GLint r, GLint q ) {
	fprintf( glw_state.log_fp, "glTexCoord4i\n" );
	fflush( glw_state.log_fp );
	dllTexCoord4i( s, t, r, q );
}

static void QGLAPI logTexCoord4iv( const GLint *v ) {
	fprintf( glw_state.log_fp, "glTexCoord4iv\n" );
	fflush( glw_state.log_fp );
	dllTexCoord4iv( v );
}

static void QGLAPI logTexCoord4s( GLshort s, GLshort t, GLshort r, GLshort q ) {
	fprintf( glw_state.log_fp, "glTexCoord4s\n" );
	fflush( glw_state.log_fp );
	dllTexCoord4s( s, t, r, q );
}

static void QGLAPI logTexCoord4sv( const GLshort *v ) {
	fprintf( glw_state.log_fp, "glTexCoord4sv\n" );
	fflush( glw_state.log_fp );
	dllTexCoord4sv( v );
}

static void QGLAPI logTexCoordPointer( GLint size, GLenum type, GLsizei stride, const GLvoid *pointer ) {
	const char *pointerName = PointerToString( pointer );

	fprintf( glw_state.log_fp, "glTexCoordPointer( %d, %s, %d, %s )\n", size, TypeToString( type ), stride, pointerName );
	fflush( glw_state.log_fp );
	dllTexCoordPointer( size, type, stride, pointer );
}

static void QGLAPI logTexEnvf( GLenum target, GLenum pname, GLfloat param ) {
	char targetName[1024];

	strcpy( targetName, CapToString( target ) );
	fprintf( glw_state.log_fp, "glTexEnvf( %s, %s, %g )\n", targetName, CapToString( pname ), param );
	fflush( glw_state.log_fp );
	dllTexEnvf( target, pname, param );
}

static void QGLAPI logTexEnvfv( GLenum target, GLenum pname, const GLfloat *params ) {
	fprintf( glw_state.log_fp, "glTexEnvfv\n" );
	fflush( glw_state.log_fp );
	dllTexEnvfv( target, pname, params );
}

static void QGLAPI logTexEnvi( GLenum target, GLenum pname, GLint param ) {
	char targetName[1024];
	char paramName[1024];

	/* CapToString reuses its buffer */
	strcpy( targetName, CapToString( target ) );
	strcpy( paramName, CapToString( param ) );
	fprintf( glw_state.log_fp, "glTexEnvi( %s, %s, %s )\n", targetName, CapToString( pname ), paramName );
	fflush( glw_state.log_fp );
	dllTexEnvi( target, pname, param );
}

static void QGLAPI logTexEnviv( GLenum target, GLenum pname, const GLint *params ) {
	fprintf( glw_state.log_fp, "glTexEnviv\n" );
	fflush( glw_state.log_fp );
	dllTexEnviv( target, pname, params );
}

static void QGLAPI logTexGend( GLenum coord, GLenum pname, GLdouble param ) {
	fprintf( glw_state.log_fp, "glTexGend\n" );
	fflush( glw_state.log_fp );
	dllTexGend( coord, pname, param );
}

static void QGLAPI logTexGendv( GLenum coord, GLenum pname, const GLdouble *params ) {
	fprintf( glw_state.log_fp, "glTexGendv\n" );
	fflush( glw_state.log_fp );
	dllTexGendv( coord, pname, params );
}

static void QGLAPI logTexGenf( GLenum coord, GLenum pname, GLfloat param ) {
	fprintf( glw_state.log_fp, "glTexGenf\n" );
	fflush( glw_state.log_fp );
	dllTexGenf( coord, pname, param );
}

static void QGLAPI logTexGenfv( GLenum coord, GLenum pname, const GLfloat *params ) {
	fprintf( glw_state.log_fp, "glTexGenfv\n" );
	fflush( glw_state.log_fp );
	dllTexGenfv( coord, pname, params );
}

static void QGLAPI logTexGeni( GLenum coord, GLenum pname, GLint param ) {
	fprintf( glw_state.log_fp, "glTexGeni\n" );
	fflush( glw_state.log_fp );
	dllTexGeni( coord, pname, param );
}

static void QGLAPI logTexGeniv( GLenum coord, GLenum pname, const GLint *params ) {
	fprintf( glw_state.log_fp, "glTexGeniv\n" );
	fflush( glw_state.log_fp );
	dllTexGeniv( coord, pname, params );
}

static void QGLAPI logTexImage1D( GLenum target, GLint level, GLint internalformat, GLsizei width, GLint border, GLenum format, GLenum type, const GLvoid *pixels ) {
	fprintf( glw_state.log_fp, "glTexImage1D\n" );
	fflush( glw_state.log_fp );
	dllTexImage1D( target, level, internalformat, width, border, format, type, pixels );
}

static void QGLAPI logTexImage2D( GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const GLvoid *pixels ) {
	fprintf( glw_state.log_fp, "glTexImage2D\n" );
	fflush( glw_state.log_fp );
	dllTexImage2D( target, level, internalformat, width, height, border, format, type, pixels );
}

static void QGLAPI logTexParameterf( GLenum target, GLenum pname, GLfloat param ) {
	fprintf( glw_state.log_fp, "glTexParameterf( 0x%x, 0x%x, %f )\n", target, pname, param );
	fflush( glw_state.log_fp );
	dllTexParameterf( target, pname, param );
}

static void QGLAPI logTexParameterfv( GLenum target, GLenum pname, const GLfloat *params ) {
	fprintf( glw_state.log_fp, "glTexParameterfv\n" );
	fflush( glw_state.log_fp );
	dllTexParameterfv( target, pname, params );
}

static void QGLAPI logTexParameteri( GLenum target, GLenum pname, GLint param ) {
	fprintf( glw_state.log_fp, "glTexParameteri( 0x%x, 0x%x, 0x%x )\n", target, pname, param );
	fflush( glw_state.log_fp );
	dllTexParameteri( target, pname, param );
}

static void QGLAPI logTexParameteriv( GLenum target, GLenum pname, const GLint *params ) {
	fprintf( glw_state.log_fp, "glTexParameteriv\n" );
	fflush( glw_state.log_fp );
	dllTexParameteriv( target, pname, params );
}

static void QGLAPI logTexSubImage1D( GLenum target, GLint level, GLint xoffset, GLsizei width, GLenum format, GLenum type, const GLvoid *pixels ) {
	fprintf( glw_state.log_fp, "glTexSubImage1D\n" );
	fflush( glw_state.log_fp );
	dllTexSubImage1D( target, level, xoffset, width, format, type, pixels );
}

static void QGLAPI logTexSubImage2D( GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLenum type, const GLvoid *pixels ) {
	fprintf( glw_state.log_fp, "glTexSubImage2D\n" );
	fflush( glw_state.log_fp );
	dllTexSubImage2D( target, level, xoffset, yoffset, width, height, format, type, pixels );
}

static void QGLAPI logTranslated( GLdouble x, GLdouble y, GLdouble z ) {
	fprintf( glw_state.log_fp, "glTranslated\n" );
	fflush( glw_state.log_fp );
	dllTranslated( x, y, z );
}

static void QGLAPI logTranslatef( GLfloat x, GLfloat y, GLfloat z ) {
	fprintf( glw_state.log_fp, "glTranslatef\n" );
	fflush( glw_state.log_fp );
	dllTranslatef( x, y, z );
}

static void QGLAPI logVertex2d( GLdouble x, GLdouble y ) {
	fprintf( glw_state.log_fp, "glVertex2d\n" );
	fflush( glw_state.log_fp );
	dllVertex2d( x, y );
}

static void QGLAPI logVertex2dv( const GLdouble *v ) {
	fprintf( glw_state.log_fp, "glVertex2dv\n" );
	fflush( glw_state.log_fp );
	dllVertex2dv( v );
}

static void QGLAPI logVertex2f( GLfloat x, GLfloat y ) {
	fprintf( glw_state.log_fp, "glVertex2f\n" );
	fflush( glw_state.log_fp );
	dllVertex2f( x, y );
}

static void QGLAPI logVertex2fv( const GLfloat *v ) {
	fprintf( glw_state.log_fp, "glVertex2fv\n" );
	fflush( glw_state.log_fp );
	dllVertex2fv( v );
}

static void QGLAPI logVertex2i( GLint x, GLint y ) {
	fprintf( glw_state.log_fp, "glVertex2i\n" );
	fflush( glw_state.log_fp );
	dllVertex2i( x, y );
}

static void QGLAPI logVertex2iv( const GLint *v ) {
	fprintf( glw_state.log_fp, "glVertex2iv\n" );
	fflush( glw_state.log_fp );
	dllVertex2iv( v );
}

static void QGLAPI logVertex2s( GLshort x, GLshort y ) {
	fprintf( glw_state.log_fp, "glVertex2s\n" );
	fflush( glw_state.log_fp );
	dllVertex2s( x, y );
}

static void QGLAPI logVertex2sv( const GLshort *v ) {
	fprintf( glw_state.log_fp, "glVertex2sv\n" );
	fflush( glw_state.log_fp );
	dllVertex2sv( v );
}

static void QGLAPI logVertex3d( GLdouble x, GLdouble y, GLdouble z ) {
	fprintf( glw_state.log_fp, "glVertex3d\n" );
	fflush( glw_state.log_fp );
	dllVertex3d( x, y, z );
}

static void QGLAPI logVertex3dv( const GLdouble *v ) {
	fprintf( glw_state.log_fp, "glVertex3dv\n" );
	fflush( glw_state.log_fp );
	dllVertex3dv( v );
}

static void QGLAPI logVertex3f( GLfloat x, GLfloat y, GLfloat z ) {
	fprintf( glw_state.log_fp, "glVertex3f\n" );
	fflush( glw_state.log_fp );
	dllVertex3f( x, y, z );
}

static void QGLAPI logVertex3fv( const GLfloat *v ) {
	fprintf( glw_state.log_fp, "glVertex3fv\n" );
	fflush( glw_state.log_fp );
	dllVertex3fv( v );
}

static void QGLAPI logVertex3i( GLint x, GLint y, GLint z ) {
	fprintf( glw_state.log_fp, "glVertex3i\n" );
	fflush( glw_state.log_fp );
	dllVertex3i( x, y, z );
}

static void QGLAPI logVertex3iv( const GLint *v ) {
	fprintf( glw_state.log_fp, "glVertex3iv\n" );
	fflush( glw_state.log_fp );
	dllVertex3iv( v );
}

static void QGLAPI logVertex3s( GLshort x, GLshort y, GLshort z ) {
	fprintf( glw_state.log_fp, "glVertex3s\n" );
	fflush( glw_state.log_fp );
	dllVertex3s( x, y, z );
}

static void QGLAPI logVertex3sv( const GLshort *v ) {
	fprintf( glw_state.log_fp, "glVertex3sv\n" );
	fflush( glw_state.log_fp );
	dllVertex3sv( v );
}

static void QGLAPI logVertex4d( GLdouble x, GLdouble y, GLdouble z, GLdouble w ) {
	fprintf( glw_state.log_fp, "glVertex4d\n" );
	fflush( glw_state.log_fp );
	dllVertex4d( x, y, z, w );
}

static void QGLAPI logVertex4dv( const GLdouble *v ) {
	fprintf( glw_state.log_fp, "glVertex4dv\n" );
	fflush( glw_state.log_fp );
	dllVertex4dv( v );
}

static void QGLAPI logVertex4f( GLfloat x, GLfloat y, GLfloat z, GLfloat w ) {
	fprintf( glw_state.log_fp, "glVertex4f\n" );
	fflush( glw_state.log_fp );
	dllVertex4f( x, y, z, w );
}

static void QGLAPI logVertex4fv( const GLfloat *v ) {
	fprintf( glw_state.log_fp, "glVertex4fv\n" );
	fflush( glw_state.log_fp );
	dllVertex4fv( v );
}

static void QGLAPI logVertex4i( GLint x, GLint y, GLint z, GLint w ) {
	fprintf( glw_state.log_fp, "glVertex4i\n" );
	fflush( glw_state.log_fp );
	dllVertex4i( x, y, z, w );
}

static void QGLAPI logVertex4iv( const GLint *v ) {
	fprintf( glw_state.log_fp, "glVertex4iv\n" );
	fflush( glw_state.log_fp );
	dllVertex4iv( v );
}

static void QGLAPI logVertex4s( GLshort x, GLshort y, GLshort z, GLshort w ) {
	fprintf( glw_state.log_fp, "glVertex4s\n" );
	fflush( glw_state.log_fp );
	dllVertex4s( x, y, z, w );
}

static void QGLAPI logVertex4sv( const GLshort *v ) {
	fprintf( glw_state.log_fp, "glVertex4sv\n" );
	fflush( glw_state.log_fp );
	dllVertex4sv( v );
}

static void QGLAPI logVertexPointer( GLint size, GLenum type, GLsizei stride, const GLvoid *pointer ) {
	const char *pointerName = PointerToString( pointer );

	fprintf( glw_state.log_fp, "glVertexPointer( %d, %s, %d, %s )\n", size, TypeToString( type ), stride, pointerName );
	fflush( glw_state.log_fp );
	dllVertexPointer( size, type, stride, pointer );
}

static void QGLAPI logViewport( GLint x, GLint y, GLsizei width, GLsizei height ) {
	fprintf( glw_state.log_fp, "glViewport( %d, %d, %d, %d )\n", x, y, width, height );
	fflush( glw_state.log_fp );
	dllViewport( x, y, width, height );
}

static BOOL WINAPI logwglCopyContext( HGLRC hglrcSrc, HGLRC hglrcDst, UINT mask ) {
	fprintf( glw_state.log_fp, "wglCopyContext\n" );
	fflush( glw_state.log_fp );
	return dllwglCopyContext( hglrcSrc, hglrcDst, mask );
}

static HGLRC WINAPI logwglCreateContext( HDC hdc ) {
	fprintf( glw_state.log_fp, "wglCreateContext\n" );
	fflush( glw_state.log_fp );
	return dllwglCreateContext( hdc );
}

static HGLRC WINAPI logwglCreateLayerContext( HDC hdc, int iLayerPlane ) {
	fprintf( glw_state.log_fp, "wglCreateLayerContext\n" );
	fflush( glw_state.log_fp );
	return dllwglCreateLayerContext( hdc, iLayerPlane );
}

static BOOL WINAPI logwglDeleteContext( HGLRC hglrc ) {
	fprintf( glw_state.log_fp, "wglDeleteContext\n" );
	fflush( glw_state.log_fp );
	return dllwglDeleteContext( hglrc );
}

static HGLRC WINAPI logwglGetCurrentContext( VOID ) {
	fprintf( glw_state.log_fp, "wglGetCurrentContext\n" );
	fflush( glw_state.log_fp );
	return dllwglGetCurrentContext();
}

static HDC WINAPI logwglGetCurrentDC( VOID ) {
	fprintf( glw_state.log_fp, "wglGetCurrentDC\n" );
	fflush( glw_state.log_fp );
	return dllwglGetCurrentDC();
}

static PROC WINAPI logwglGetProcAddress( LPCSTR lpszProc ) {
	fprintf( glw_state.log_fp, "wglGetProcAddress\n" );
	fflush( glw_state.log_fp );
	return dllwglGetProcAddress( lpszProc );
}

static BOOL WINAPI logwglMakeCurrent( HDC hdc, HGLRC hglrc ) {
	fprintf( glw_state.log_fp, "wglMakeCurrent\n" );
	fflush( glw_state.log_fp );
	return dllwglMakeCurrent( hdc, hglrc );
}

static BOOL WINAPI logwglShareLists( HGLRC hglrc1, HGLRC hglrc2 ) {
	fprintf( glw_state.log_fp, "wglShareLists\n" );
	fflush( glw_state.log_fp );
	return dllwglShareLists( hglrc1, hglrc2 );
}

static BOOL WINAPI logwglUseFontBitmaps( HDC hdc, DWORD first, DWORD count, DWORD listBase ) {
	fprintf( glw_state.log_fp, "wglUseFontBitmaps\n" );
	fflush( glw_state.log_fp );
	return dllwglUseFontBitmaps( hdc, first, count, listBase );
}

static BOOL WINAPI logwglUseFontOutlines( HDC hdc, DWORD first, DWORD count, DWORD listBase, FLOAT deviation, FLOAT extrusion, int format, LPGLYPHMETRICSFLOAT lpgmf ) {
	fprintf( glw_state.log_fp, "wglUseFontOutlines\n" );
	fflush( glw_state.log_fp );
	return dllwglUseFontOutlines( hdc, first, count, listBase, deviation, extrusion, format, lpgmf );
}

static BOOL WINAPI logwglDescribeLayerPlane( HDC hdc, int iPixelFormat, int iLayerPlane, UINT nBytes, LPLAYERPLANEDESCRIPTOR plpd ) {
	fprintf( glw_state.log_fp, "wglDescribeLayerPlane\n" );
	fflush( glw_state.log_fp );
	return dllwglDescribeLayerPlane( hdc, iPixelFormat, iLayerPlane, nBytes, plpd );
}

static int WINAPI logwglSetLayerPaletteEntries( HDC hdc, int iLayerPlane, int iStart, int cEntries, CONST COLORREF *pcr ) {
	fprintf( glw_state.log_fp, "wglSetLayerPaletteEntries\n" );
	fflush( glw_state.log_fp );
	return dllwglSetLayerPaletteEntries( hdc, iLayerPlane, iStart, cEntries, pcr );
}

static int WINAPI logwglGetLayerPaletteEntries( HDC hdc, int iLayerPlane, int iStart, int cEntries, COLORREF *pcr ) {
	fprintf( glw_state.log_fp, "wglGetLayerPaletteEntries\n" );
	fflush( glw_state.log_fp );
	return dllwglGetLayerPaletteEntries( hdc, iLayerPlane, iStart, cEntries, pcr );
}

static BOOL WINAPI logwglRealizeLayerPalette( HDC hdc, int iLayerPlane, BOOL bRealize ) {
	fprintf( glw_state.log_fp, "wglRealizeLayerPalette\n" );
	fflush( glw_state.log_fp );
	return dllwglRealizeLayerPalette( hdc, iLayerPlane, bRealize );
}

static BOOL WINAPI logwglSwapLayerBuffers( HDC hdc, UINT fuPlanes ) {
	fprintf( glw_state.log_fp, "wglSwapLayerBuffers\n" );
	fflush( glw_state.log_fp );
	return dllwglSwapLayerBuffers( hdc, fuPlanes );
}

static void QGLAPI logActiveTextureARB( GLenum texture ) {
	fprintf( glw_state.log_fp, "glActiveTextureARB( GL_TEXTURE%i_ARB )\n", texture - GL_TEXTURE0_ARB );
	fflush( glw_state.log_fp );
	dllActiveTextureARB( texture );
}

static void QGLAPI logAlphaFragmentOp1ATI( GLenum op, GLuint dst, GLuint dstMod, GLuint arg1, GLuint arg1Rep, GLuint arg1Mod ) {
	fprintf( glw_state.log_fp, "glAlphaFragmentOp1ATI\n" );
	fflush( glw_state.log_fp );
	dllAlphaFragmentOp1ATI( op, dst, dstMod, arg1, arg1Rep, arg1Mod );
}

static void QGLAPI logAlphaFragmentOp2ATI( GLenum op, GLuint dst, GLuint dstMod, GLuint arg1, GLuint arg1Rep, GLuint arg1Mod, GLuint arg2, GLuint arg2Rep, GLuint arg2Mod ) {
	fprintf( glw_state.log_fp, "glAlphaFragmentOp2ATI\n" );
	fflush( glw_state.log_fp );
	dllAlphaFragmentOp2ATI( op, dst, dstMod, arg1, arg1Rep, arg1Mod, arg2, arg2Rep, arg2Mod );
}

static void QGLAPI logAlphaFragmentOp3ATI( GLenum op, GLuint dst, GLuint dstMod, GLuint arg1, GLuint arg1Rep, GLuint arg1Mod, GLuint arg2, GLuint arg2Rep, GLuint arg2Mod, GLuint arg3, GLuint arg3Rep, GLuint arg3Mod ) {
	fprintf( glw_state.log_fp, "glAlphaFragmentOp3ATI\n" );
	fflush( glw_state.log_fp );
	dllAlphaFragmentOp3ATI( op, dst, dstMod, arg1, arg1Rep, arg1Mod, arg2, arg2Rep, arg2Mod, arg3, arg3Rep, arg3Mod );
}

static void QGLAPI logArrayObjectATI( GLenum array, GLint size, GLenum type, GLsizei stride, GLuint buffer, GLuint offset ) {
	fprintf( glw_state.log_fp, "glArrayObjectATI\n" );
	fflush( glw_state.log_fp );
	dllArrayObjectATI( array, size, type, stride, buffer, offset );
}

static void QGLAPI logBeginFragmentShaderATI( void ) {
	fprintf( glw_state.log_fp, "glBeginFragmentShaderATI\n" );
	fflush( glw_state.log_fp );
	dllBeginFragmentShaderATI();
}

static void QGLAPI logBindBufferARB( GLenum target, GLuint buffer ) {
	fprintf( glw_state.log_fp, "glBindBufferARB( %s, %u )\n", CapToString( target ), buffer );
	fflush( glw_state.log_fp );
	dllBindBufferARB( target, buffer );
}

static void QGLAPI logBindFragmentShaderATI( GLuint id ) {
	fprintf( glw_state.log_fp, "glBindFragmentShaderATI( %u )\n", id );
	fflush( glw_state.log_fp );
	dllBindFragmentShaderATI( id );
}

static void QGLAPI logBindProgramARB( GLenum target, GLuint program ) {
	fprintf( glw_state.log_fp, "glBindProgramARB( %s, %u )\n", CapToString( target ), program );
	fflush( glw_state.log_fp );
	dllBindProgramARB( target, program );
}

static void QGLAPI logBufferDataARB( GLenum target, GLsizei size, const GLvoid *data, GLenum usage ) {
	fprintf( glw_state.log_fp, "glBufferDataARB( %s, %u, %p, %s )\n", CapToString( target ), size, data, CapToString( usage ) );
	fflush( glw_state.log_fp );
	dllBufferDataARB( target, size, data, usage );
}

static void QGLAPI logBufferSubDataARB( GLenum target, GLint offset, GLsizei size, const GLvoid *data ) {
	fprintf( glw_state.log_fp, "glBufferSubDataARB\n" );
	fflush( glw_state.log_fp );
	dllBufferSubDataARB( target, offset, size, data );
}

static void QGLAPI logClientActiveTextureARB( GLenum texture ) {
	fprintf( glw_state.log_fp, "glClientActiveTextureARB( GL_TEXTURE%i_ARB )\n", texture - GL_TEXTURE0_ARB );
	fflush( glw_state.log_fp );
	dllClientActiveTextureARB( texture );
}

static void QGLAPI logColorFragmentOp1ATI( GLenum op, GLuint dst, GLuint dstMask, GLuint dstMod, GLuint arg1, GLuint arg1Rep, GLuint arg1Mod ) {
	fprintf( glw_state.log_fp, "glColorFragmentOp1ATI\n" );
	fflush( glw_state.log_fp );
	dllColorFragmentOp1ATI( op, dst, dstMask, dstMod, arg1, arg1Rep, arg1Mod );
}

static void QGLAPI logColorFragmentOp2ATI( GLenum op, GLuint dst, GLuint dstMask, GLuint dstMod, GLuint arg1, GLuint arg1Rep, GLuint arg1Mod, GLuint arg2, GLuint arg2Rep, GLuint arg2Mod ) {
	fprintf( glw_state.log_fp, "glColorFragmentOp2ATI\n" );
	fflush( glw_state.log_fp );
	dllColorFragmentOp2ATI( op, dst, dstMask, dstMod, arg1, arg1Rep, arg1Mod, arg2, arg2Rep, arg2Mod );
}

static void QGLAPI logColorFragmentOp3ATI( GLenum op, GLuint dst, GLuint dstMask, GLuint dstMod, GLuint arg1, GLuint arg1Rep, GLuint arg1Mod, GLuint arg2, GLuint arg2Rep, GLuint arg2Mod, GLuint arg3, GLuint arg3Rep, GLuint arg3Mod ) {
	fprintf( glw_state.log_fp, "glColorFragmentOp3ATI\n" );
	fflush( glw_state.log_fp );
	dllColorFragmentOp3ATI( op, dst, dstMask, dstMod, arg1, arg1Rep, arg1Mod, arg2, arg2Rep, arg2Mod, arg3, arg3Rep, arg3Mod );
}

static void QGLAPI logCombinerInputNV( GLenum stage, GLenum portion, GLenum variable, GLenum input, GLenum mapping, GLenum componentUsage ) {
	fprintf( glw_state.log_fp, "glCombinerInputNV\n" );
	fflush( glw_state.log_fp );
	dllCombinerInputNV( stage, portion, variable, input, mapping, componentUsage );
}

static void QGLAPI logCombinerOutputNV( GLenum stage, GLenum portion, GLenum abOutput, GLenum cdOutput, GLenum sumOutput, GLenum scale, GLenum bias, GLboolean abDotProduct, GLboolean cdDotProduct, GLboolean muxSum ) {
	fprintf( glw_state.log_fp, "glCombinerOutputNV\n" );
	fflush( glw_state.log_fp );
	dllCombinerOutputNV( stage, portion, abOutput, cdOutput, sumOutput, scale, bias, abDotProduct, cdDotProduct, muxSum );
}

static void QGLAPI logCombinerParameterfNV( GLenum pname, GLfloat param ) {
	fprintf( glw_state.log_fp, "glCombinerParameterfNV\n" );
	fflush( glw_state.log_fp );
	dllCombinerParameterfNV( pname, param );
}

static void QGLAPI logCombinerParameterfvNV( GLenum pname, const GLfloat *params ) {
	fprintf( glw_state.log_fp, "glCombinerParameterfvNV\n" );
	fflush( glw_state.log_fp );
	dllCombinerParameterfvNV( pname, params );
}

static void QGLAPI logCombinerParameteriNV( GLenum pname, GLint param ) {
	fprintf( glw_state.log_fp, "glCombinerParameteriNV\n" );
	fflush( glw_state.log_fp );
	dllCombinerParameteriNV( pname, param );
}

static void QGLAPI logCombinerParameterivNV( GLenum pname, const GLint *params ) {
	fprintf( glw_state.log_fp, "glCombinerParameterivNV\n" );
	fflush( glw_state.log_fp );
	dllCombinerParameterivNV( pname, params );
}

static void QGLAPI logCombinerStageParameterfvNV( GLenum stage, GLenum pname, const GLfloat *params ) {
	fprintf( glw_state.log_fp, "glCombinerStageParameterfvNV\n" );
	fflush( glw_state.log_fp );
	dllCombinerStageParameterfvNV( stage, pname, params );
}

static void QGLAPI logCompressedTexImage1DARB( GLenum target, GLint level, GLenum internalformat, GLsizei width, GLint border, GLsizei imageSize, const GLvoid *data ) {
	fprintf( glw_state.log_fp, "glCompressedTexImage1DARB\n" );
	fflush( glw_state.log_fp );
	dllCompressedTexImage1DARB( target, level, internalformat, width, border, imageSize, data );
}

static void QGLAPI logCompressedTexImage2DARB( GLenum target, GLint level, GLenum internalformat, GLsizei width, GLsizei height, GLint border, GLsizei imageSize, const GLvoid *data ) {
	fprintf( glw_state.log_fp, "glCompressedTexImage2DARB\n" );
	fflush( glw_state.log_fp );
	dllCompressedTexImage2DARB( target, level, internalformat, width, height, border, imageSize, data );
}

static void QGLAPI logCompressedTexImage3DARB( GLenum target, GLint level, GLenum internalformat, GLsizei width, GLsizei height, GLsizei depth, GLint border, GLsizei imageSize, const GLvoid *data ) {
	fprintf( glw_state.log_fp, "glCompressedTexImage3DARB\n" );
	fflush( glw_state.log_fp );
	dllCompressedTexImage3DARB( target, level, internalformat, width, height, depth, border, imageSize, data );
}

static void QGLAPI logCompressedTexSubImage1D( GLenum target, GLint level, GLint xoffset, GLsizei width, GLenum format, GLsizei imageSize, const GLvoid *data ) {
	fprintf( glw_state.log_fp, "glCompressedTexSubImage1DARB\n" );
	fflush( glw_state.log_fp );
	dllCompressedTexSubImage1D( target, level, xoffset, width, format, imageSize, data );
}

static void QGLAPI logCompressedTexSubImage2DARB( GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLsizei imageSize, const GLvoid *data ) {
	fprintf( glw_state.log_fp, "glCompressedTexSubImage2DARB\n" );
	fflush( glw_state.log_fp );
	dllCompressedTexSubImage2DARB( target, level, xoffset, yoffset, width, height, format, imageSize, data );
}

static void QGLAPI logCompressedTexSubImage3DARB( GLenum target, GLint level, GLint xoffset, GLint yoffset, GLint zoffset, GLsizei width, GLsizei height, GLsizei depth, GLenum format, GLsizei imageSize, const GLvoid *data ) {
	fprintf( glw_state.log_fp, "glCompressedTexSubImage3DARB\n" );
	fflush( glw_state.log_fp );
	dllCompressedTexSubImage3DARB( target, level, xoffset, yoffset, zoffset, width, height, depth, format, imageSize, data );
}

static void QGLAPI logDeleteBuffersARB( GLsizei n, const GLuint *buffers ) {
	fprintf( glw_state.log_fp, "glDeleteBuffersARB\n" );
	fflush( glw_state.log_fp );
	dllDeleteBuffersARB( n, buffers );
}

static void QGLAPI logDeleteFencesNV( GLsizei n, const GLuint *fences ) {
	fprintf( glw_state.log_fp, "glDeleteFencesNV\n" );
	fflush( glw_state.log_fp );
	dllDeleteFencesNV( n, fences );
}

static void QGLAPI logDeleteFragmentShaderATI( GLuint id ) {
	fprintf( glw_state.log_fp, "glDeleteFragmentShaderATI\n" );
	fflush( glw_state.log_fp );
	dllDeleteFragmentShaderATI( id );
}

static void QGLAPI logDeleteProgramsARB( GLsizei n, const GLuint *programs ) {
	fprintf( glw_state.log_fp, "glDeleteProgramsARB\n" );
	fflush( glw_state.log_fp );
	dllDeleteProgramsARB( n, programs );
}

static void QGLAPI logDisableVertexAttribArrayARB( GLuint index ) {
	fprintf( glw_state.log_fp, "glDisableVertexAttribArrayARB\n" );
	fflush( glw_state.log_fp );
	dllDisableVertexAttribArrayARB( index );
}

static void QGLAPI logDrawElementArrayATI( GLenum mode, GLsizei count ) {
	fprintf( glw_state.log_fp, "glDrawElementArrayATI\n" );
	fflush( glw_state.log_fp );
	dllDrawElementArrayATI( mode, count );
}

static void QGLAPI logDrawRangeElementArrayATI( GLenum mode, GLuint start, GLuint end, GLsizei count ) {
	fprintf( glw_state.log_fp, "glDrawRangeElementArrayATI\n" );
	fflush( glw_state.log_fp );
	dllDrawRangeElementArrayATI( mode, start, end, count );
}

static void QGLAPI logDrawRangeElementsEXT( GLenum mode, GLuint start, GLuint end, GLsizei count, GLenum type, const GLvoid *indices ) {
	const char *indicesName = PointerToString( indices );
	const char *typeName    = TypeToString( type );

	fprintf( glw_state.log_fp, "glDrawRangeElementsEXT( %s, %u, %u, %d, %s, %s )\n",
				 PrimToString( mode ), start, end, count, typeName, indicesName );
	fflush( glw_state.log_fp );
	dllDrawRangeElementsEXT( mode, start, end, count, type, indices );
}

static void QGLAPI logElementPointerATI( GLenum type, const GLvoid *pointer ) {
	fprintf( glw_state.log_fp, "glElementPointerATI\n" );
	fflush( glw_state.log_fp );
	dllElementPointerATI( type, pointer );
}

static void QGLAPI logEnableVertexAttribArrayARB( GLuint index ) {
	fprintf( glw_state.log_fp, "glEnableVertexAttribArrayARB\n" );
	fflush( glw_state.log_fp );
	dllEnableVertexAttribArrayARB( index );
}

static void QGLAPI logEndFragmentShaderATI( void ) {
	fprintf( glw_state.log_fp, "glEndFragmentShaderATI\n" );
	fflush( glw_state.log_fp );
	dllEndFragmentShaderATI();
}

static void QGLAPI logFinalCombinerInputNV( GLenum variable, GLenum input, GLenum mapping, GLenum componentUsage ) {
	fprintf( glw_state.log_fp, "glFinalCombinerInputNV\n" );
	fflush( glw_state.log_fp );
	dllFinalCombinerInputNV( variable, input, mapping, componentUsage );
}

static void QGLAPI logFinishFenceNV( GLuint fence ) {
	fprintf( glw_state.log_fp, "glFinishFenceNV( %d )\n", fence );
	fflush( glw_state.log_fp );
	dllFinishFenceNV( fence );
}

static void QGLAPI logFlushVertexArrayRangeNV( void ) {
	fprintf( glw_state.log_fp, "glFlushVertexArrayRangeNV\n" );
	fflush( glw_state.log_fp );
	dllFlushVertexArrayRangeNV();
}

static void QGLAPI logFreeObjectBufferATI( GLuint buffer ) {
	fprintf( glw_state.log_fp, "glFreeObjectBufferATI\n" );
	fflush( glw_state.log_fp );
	dllFreeObjectBufferATI( buffer );
}

static void QGLAPI logGenBuffersARB( GLsizei n, GLuint *buffers ) {
	fprintf( glw_state.log_fp, "glGenBuffersARB\n" );
	fflush( glw_state.log_fp );
	dllGenBuffersARB( n, buffers );
}

static void QGLAPI logGenFencesNV( GLsizei n, GLuint *fences ) {
	fprintf( glw_state.log_fp, "glGenFencesNV\n" );
	fflush( glw_state.log_fp );
	dllGenFencesNV( n, fences );
}

static GLuint QGLAPI logGenFragmentShadersATI( GLuint range ) {
	fprintf( glw_state.log_fp, "glGenFragmentShadersATI\n" );
	fflush( glw_state.log_fp );
	return dllGenFragmentShadersATI( range );
}

static void QGLAPI logGenProgramsARB( GLsizei n, GLuint *programs ) {
	fprintf( glw_state.log_fp, "glGenProgramsARB\n" );
	fflush( glw_state.log_fp );
	dllGenProgramsARB( n, programs );
}

static void QGLAPI logGetArrayObjectfvATI( GLenum array, GLenum pname, GLfloat *params ) {
	fprintf( glw_state.log_fp, "glGetArrayObjectfvATI\n" );
	fflush( glw_state.log_fp );
	dllGetArrayObjectfvATI( array, pname, params );
}

static void QGLAPI logGetArrayObjectivATI( GLenum array, GLenum pname, GLint *params ) {
	fprintf( glw_state.log_fp, "glGetArrayObjectivATI\n" );
	fflush( glw_state.log_fp );
	dllGetArrayObjectivATI( array, pname, params );
}

static void QGLAPI logGetBufferParameterivARB( GLenum target, GLenum pname, GLint *params ) {
	fprintf( glw_state.log_fp, "glGetBufferParameterivARB\n" );
	fflush( glw_state.log_fp );
	dllGetBufferParameterivARB( target, pname, params );
}

static void QGLAPI logGetBufferPointervARB( GLenum target, GLenum pname, GLvoid **params ) {
	fprintf( glw_state.log_fp, "glGetBufferPointervARB\n" );
	fflush( glw_state.log_fp );
	dllGetBufferPointervARB( target, pname, params );
}

static void QGLAPI logGetBufferSubDataARB( GLenum target, GLint offset, GLsizei size, GLvoid *data ) {
	fprintf( glw_state.log_fp, "glGetBufferSubDataARB\n" );
	fflush( glw_state.log_fp );
	dllGetBufferSubDataARB( target, offset, size, data );
}

static void QGLAPI logGetCombinerInputParameterfvNV( GLenum stage, GLenum portion, GLenum variable, GLenum pname, GLfloat *params ) {
	fprintf( glw_state.log_fp, "glGetCombinerInputParameterfvNV\n" );
	fflush( glw_state.log_fp );
	dllGetCombinerInputParameterfvNV( stage, portion, variable, pname, params );
}

static void QGLAPI logGetCombinerInputParameterivNV( GLenum stage, GLenum portion, GLenum variable, GLenum pname, GLint *params ) {
	fprintf( glw_state.log_fp, "glGetCombinerInputParameterivNV\n" );
	fflush( glw_state.log_fp );
	dllGetCombinerInputParameterivNV( stage, portion, variable, pname, params );
}

static void QGLAPI logGetCombinerOutputParameterfvNV( GLenum stage, GLenum portion, GLenum pname, GLfloat *params ) {
	fprintf( glw_state.log_fp, "glGetCombinerOutputParameterfvNV\n" );
	fflush( glw_state.log_fp );
	dllGetCombinerOutputParameterfvNV( stage, portion, pname, params );
}

static void QGLAPI logGetCombinerOutputParameterivNV( GLenum stage, GLenum portion, GLenum pname, GLint *params ) {
	fprintf( glw_state.log_fp, "glGetCombinerOutputParameterivNV\n" );
	fflush( glw_state.log_fp );
	dllGetCombinerOutputParameterivNV( stage, portion, pname, params );
}

static void QGLAPI logGetCombinerStageParameterfvNV( GLenum stage, GLenum pname, GLfloat *params ) {
	fprintf( glw_state.log_fp, "glGetCombinerStageParameterfvNV\n" );
	fflush( glw_state.log_fp );
	dllGetCombinerStageParameterfvNV( stage, pname, params );
}

static void QGLAPI logGetCompressedTexImage( GLenum target, GLint level, GLvoid *img ) {
	fprintf( glw_state.log_fp, "glGetCompressedTexImageARB\n" );
	fflush( glw_state.log_fp );
	dllGetCompressedTexImage( target, level, img );
}

static void QGLAPI logGetFenceivNV( GLuint fence, GLenum pname, GLint *params ) {
	fprintf( glw_state.log_fp, "glGetFenceivNV\n" );
	fflush( glw_state.log_fp );
	dllGetFenceivNV( fence, pname, params );
}

static void QGLAPI logGetFinalCombinerInputParameterfvNV( GLenum variable, GLenum pname, GLfloat *params ) {
	fprintf( glw_state.log_fp, "glGetFinalCombinerInputParameterfvNV\n" );
	fflush( glw_state.log_fp );
	dllGetFinalCombinerInputParameterfvNV( variable, pname, params );
}

static void QGLAPI logGetFinalCombinerInputParameterivNV( GLenum variable, GLenum pname, GLint *params ) {
	fprintf( glw_state.log_fp, "glGetFinalCombinerInputParameterivNV\n" );
	fflush( glw_state.log_fp );
	dllGetFinalCombinerInputParameterivNV( variable, pname, params );
}

static void QGLAPI logGetObjectBufferfvATI( GLuint buffer, GLenum pname, GLfloat *params ) {
	fprintf( glw_state.log_fp, "glGetObjectBufferfvATI\n" );
	fflush( glw_state.log_fp );
	dllGetObjectBufferfvATI( buffer, pname, params );
}

static void QGLAPI logGetObjectBufferivATI( GLuint buffer, GLenum pname, GLint *params ) {
	fprintf( glw_state.log_fp, "glGetObjectBufferivATI\n" );
	fflush( glw_state.log_fp );
	dllGetObjectBufferivATI( buffer, pname, params );
}

static void QGLAPI logGetProgramEnvParameterdvARB( GLenum target, GLuint index, GLdouble *params ) {
	fprintf( glw_state.log_fp, "glGetProgramEnvParameterdvARB\n" );
	fflush( glw_state.log_fp );
	dllGetProgramEnvParameterdvARB( target, index, params );
}

static void QGLAPI logGetProgramEnvParameterfvARB( GLenum target, GLuint index, GLfloat *params ) {
	fprintf( glw_state.log_fp, "glGetProgramEnvParameterfvARB\n" );
	fflush( glw_state.log_fp );
	dllGetProgramEnvParameterfvARB( target, index, params );
}

static void QGLAPI logGetProgramLocalParameterdvARB( GLenum target, GLuint index, GLdouble *params ) {
	fprintf( glw_state.log_fp, "glGetProgramLocalParameterdvARB\n" );
	fflush( glw_state.log_fp );
	dllGetProgramLocalParameterdvARB( target, index, params );
}

static void QGLAPI logGetProgramLocalParameterfvARB( GLenum target, GLuint index, GLfloat *params ) {
	fprintf( glw_state.log_fp, "glGetProgramLocalParameterfvARB\n" );
	fflush( glw_state.log_fp );
	dllGetProgramLocalParameterfvARB( target, index, params );
}

static void QGLAPI logGetProgramStringARB( GLenum target, GLenum pname, GLvoid *string ) {
	fprintf( glw_state.log_fp, "glGetProgramStringARB\n" );
	fflush( glw_state.log_fp );
	dllGetProgramStringARB( target, pname, string );
}

static void QGLAPI logGetProgramivARB( GLenum target, GLenum pname, GLint *params ) {
	fprintf( glw_state.log_fp, "glGetProgramivARB\n" );
	fflush( glw_state.log_fp );
	dllGetProgramivARB( target, pname, params );
}

static void QGLAPI logGetVariantArrayObjectfvATI( GLuint id, GLenum pname, GLfloat *params ) {
	fprintf( glw_state.log_fp, "glGetVariantArrayObjectfvATI\n" );
	fflush( glw_state.log_fp );
	dllGetVariantArrayObjectfvATI( id, pname, params );
}

static void QGLAPI logGetVariantArrayObjectivATI( GLuint id, GLenum pname, GLint *params ) {
	fprintf( glw_state.log_fp, "glGetVariantArrayObjectivATI\n" );
	fflush( glw_state.log_fp );
	dllGetVariantArrayObjectivATI( id, pname, params );
}

static void QGLAPI logGetVertexAttribPointervARB( GLuint index, GLenum pname, GLvoid **pointer ) {
	fprintf( glw_state.log_fp, "glGetVertexAttribPointervARB\n" );
	fflush( glw_state.log_fp );
	dllGetVertexAttribPointervARB( index, pname, pointer );
}

static void QGLAPI logGetVertexAttribdvARB( GLuint index, GLenum pname, GLdouble *params ) {
	fprintf( glw_state.log_fp, "glGetVertexAttribdvARB\n" );
	fflush( glw_state.log_fp );
	dllGetVertexAttribdvARB( index, pname, params );
}

static void QGLAPI logGetVertexAttribfvARB( GLuint index, GLenum pname, GLfloat *params ) {
	fprintf( glw_state.log_fp, "glGetVertexAttribfvARB\n" );
	fflush( glw_state.log_fp );
	dllGetVertexAttribfvARB( index, pname, params );
}

static void QGLAPI logGetVertexAttribivARB( GLuint index, GLenum pname, GLint *params ) {
	fprintf( glw_state.log_fp, "glGetVertexAttribivARB\n" );
	fflush( glw_state.log_fp );
	dllGetVertexAttribivARB( index, pname, params );
}

static GLboolean QGLAPI logIsBufferARB( GLuint buffer ) {
	fprintf( glw_state.log_fp, "glIsBufferARB\n" );
	fflush( glw_state.log_fp );
	return dllIsBufferARB( buffer );
}

static GLboolean QGLAPI logIsFenceNV( GLuint fence ) {
	fprintf( glw_state.log_fp, "glIsFenceNV\n" );
	fflush( glw_state.log_fp );
	return dllIsFenceNV( fence );
}

static GLboolean QGLAPI logIsObjectBufferATI( GLuint buffer ) {
	fprintf( glw_state.log_fp, "glIsObjectBufferATI\n" );
	fflush( glw_state.log_fp );
	return dllIsObjectBufferATI( buffer );
}

static GLboolean QGLAPI logIsProgramARB( GLuint program ) {
	fprintf( glw_state.log_fp, "glIsProgramARB\n" );
	fflush( glw_state.log_fp );
	return dllIsProgramARB( program );
}

static void QGLAPI logLockArraysEXT( GLint first, GLsizei count ) {
	fprintf( glw_state.log_fp, "glLockArraysEXT\n" );
	fflush( glw_state.log_fp );
	dllLockArraysEXT( first, count );
}

static GLvoid *QGLAPI logMapBufferARB( GLenum target, GLenum access ) {
	fprintf( glw_state.log_fp, "glMapBufferARB( %s, %s )\n", CapToString( target ), CapToString( access ) );
	fflush( glw_state.log_fp );
	return dllMapBufferARB( target, access );
}

static GLuint QGLAPI logNewObjectBufferATI( GLsizei size, const GLvoid *pointer, GLenum usage ) {
	fprintf( glw_state.log_fp, "glNewObjectBufferATI\n" );
	fflush( glw_state.log_fp );
	return dllNewObjectBufferATI( size, pointer, usage );
}

static void QGLAPI logPNTrianglesfATI( GLenum pname, GLfloat param ) {
	fprintf( glw_state.log_fp, "glPNTrianglesfATI\n" );
	fflush( glw_state.log_fp );
	dllPNTrianglesfATI( pname, param );
}

static void QGLAPI logPNTrianglesiATI( GLenum pname, GLint param ) {
	fprintf( glw_state.log_fp, "glPNTrianglesiATI\n" );
	fflush( glw_state.log_fp );
	dllPNTrianglesiATI( pname, param );
}

static void QGLAPI logPassTexCoordATI( GLuint dst, GLuint coord, GLenum swizzle ) {
	fprintf( glw_state.log_fp, "glPassTexCoordATI\n" );
	fflush( glw_state.log_fp );
	dllPassTexCoordATI( dst, coord, swizzle );
}

static void QGLAPI logProgramEnvParameter4dARB( GLenum target, GLuint index, GLdouble x, GLdouble y, GLdouble z, GLdouble w ) {
	fprintf( glw_state.log_fp, "glProgramEnvParameter4dARB\n" );
	fflush( glw_state.log_fp );
	dllProgramEnvParameter4dARB( target, index, x, y, z, w );
}

static void QGLAPI logProgramEnvParameter4dvARB( GLenum target, GLuint index, const GLdouble *params ) {
	fprintf( glw_state.log_fp, "glProgramEnvParameter4dvARB\n" );
	fflush( glw_state.log_fp );
	dllProgramEnvParameter4dvARB( target, index, params );
}

static void QGLAPI logProgramEnvParameter4fARB( GLenum target, GLuint index, GLfloat x, GLfloat y, GLfloat z, GLfloat w ) {
	fprintf( glw_state.log_fp, "glProgramEnvParameter4fARB\n" );
	fflush( glw_state.log_fp );
	dllProgramEnvParameter4fARB( target, index, x, y, z, w );
}

static void QGLAPI logProgramEnvParameter4fvARB( GLenum target, GLuint index, const GLfloat *params ) {
	fprintf( glw_state.log_fp, "glProgramEnvParameter4fvARB\n" );
	fflush( glw_state.log_fp );
	dllProgramEnvParameter4fvARB( target, index, params );
}

static void QGLAPI logProgramLocalParameter4dARB( GLenum target, GLuint index, GLdouble x, GLdouble y, GLdouble z, GLdouble w ) {
	fprintf( glw_state.log_fp, "glProgramLocalParameter4dARB\n" );
	fflush( glw_state.log_fp );
	dllProgramLocalParameter4dARB( target, index, x, y, z, w );
}

static void QGLAPI logProgramLocalParameter4dvARB( GLenum target, GLuint index, const GLdouble *params ) {
	fprintf( glw_state.log_fp, "glProgramLocalParameter4dvARB\n" );
	fflush( glw_state.log_fp );
	dllProgramLocalParameter4dvARB( target, index, params );
}

static void QGLAPI logProgramLocalParameter4fARB( GLenum target, GLuint index, GLfloat x, GLfloat y, GLfloat z, GLfloat w ) {
	fprintf( glw_state.log_fp, "glProgramLocalParameter4fARB\n" );
	fflush( glw_state.log_fp );
	dllProgramLocalParameter4fARB( target, index, x, y, z, w );
}

static void QGLAPI logProgramLocalParameter4fvARB( GLenum target, GLuint index, const GLfloat *params ) {
	fprintf( glw_state.log_fp, "glProgramLocalParameter4fvARB\n" );
	fflush( glw_state.log_fp );
	dllProgramLocalParameter4fvARB( target, index, params );
}

static void QGLAPI logProgramStringARB( GLenum target, GLenum format, GLsizei len, const GLvoid *string ) {
	fprintf( glw_state.log_fp, "glProgramStringARB\n" );
	fflush( glw_state.log_fp );
	dllProgramStringARB( target, format, len, string );
}

static void QGLAPI logSampleMapATI( GLuint dst, GLuint interp, GLenum swizzle ) {
	fprintf( glw_state.log_fp, "glSampleMapATI\n" );
	fflush( glw_state.log_fp );
	dllSampleMapATI( dst, interp, swizzle );
}

static void QGLAPI logSetFenceNV( GLuint fence, GLenum condition ) {
	fprintf( glw_state.log_fp, "glSetFenceNV( %d )\n", fence );
	fflush( glw_state.log_fp );
	dllSetFenceNV( fence, condition );
}

static void QGLAPI logSetFragmentShaderConstantATI( GLuint dst, const GLfloat *value ) {
	fprintf( glw_state.log_fp, "glSetFragmentShaderConstantATI\n" );
	fflush( glw_state.log_fp );
	dllSetFragmentShaderConstantATI( dst, value );
}

static GLboolean QGLAPI logTestFenceNV( GLuint fence ) {
	fprintf( glw_state.log_fp, "glTestFenceNV\n" );
	fflush( glw_state.log_fp );
	return dllTestFenceNV( fence );
}

static void QGLAPI logUnlockArraysEXT( void ) {
	fprintf( glw_state.log_fp, "glUnlockArraysEXT\n" );
	fflush( glw_state.log_fp );
	dllUnlockArraysEXT();
}

static GLboolean QGLAPI logUnmapBufferARB( GLenum target ) {
	fprintf( glw_state.log_fp, "glUnmapBufferARB( %s )\n", CapToString( target ) );
	fflush( glw_state.log_fp );
	return dllUnmapBufferARB( target );
}

static void QGLAPI logUpdateObjectBufferATI( GLuint buffer, GLuint offset, GLsizei size, const GLvoid *pointer, GLenum preserve ) {
	fprintf( glw_state.log_fp, "glUpdateObjectBufferATI\n" );
	fflush( glw_state.log_fp );
	dllUpdateObjectBufferATI( buffer, offset, size, pointer, preserve );
}

static void QGLAPI logVariantArrayObjectATI( GLuint id, GLenum type, GLsizei stride, GLuint buffer, GLuint offset ) {
	fprintf( glw_state.log_fp, "glVariantArrayObjectATI\n" );
	fflush( glw_state.log_fp );
	dllVariantArrayObjectATI( id, type, stride, buffer, offset );
}

static void QGLAPI logVertexArrayRangeNV( GLsizei length, const GLvoid *pointer ) {
	fprintf( glw_state.log_fp, "glVertexArrayRangeNV\n" );
	fflush( glw_state.log_fp );
	dllVertexArrayRangeNV( length, pointer );
}

static void QGLAPI logVertexAttrib1dARB( GLuint index, GLdouble x ) {
	fprintf( glw_state.log_fp, "glVertexAttrib1dARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib1dARB( index, x );
}

static void QGLAPI logVertexAttrib1dvARB( GLuint index, const GLdouble *v ) {
	fprintf( glw_state.log_fp, "glVertexAttrib1dvARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib1dvARB( index, v );
}

static void QGLAPI logVertexAttrib1fARB( GLuint index, GLfloat x ) {
	fprintf( glw_state.log_fp, "glVertexAttrib1fARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib1fARB( index, x );
}

static void QGLAPI logVertexAttrib1fvARB( GLuint index, const GLfloat *v ) {
	fprintf( glw_state.log_fp, "glVertexAttrib1fvARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib1fvARB( index, v );
}

static void QGLAPI logVertexAttrib1sARB( GLuint index, GLshort x ) {
	fprintf( glw_state.log_fp, "glVertexAttrib1sARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib1sARB( index, x );
}

static void QGLAPI logVertexAttrib1svARB( GLuint index, const GLshort *v ) {
	fprintf( glw_state.log_fp, "glVertexAttrib1svARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib1svARB( index, v );
}

static void QGLAPI logVertexAttrib2dARB( GLuint index, GLdouble x, GLdouble y ) {
	fprintf( glw_state.log_fp, "glVertexAttrib2dARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib2dARB( index, x, y );
}

static void QGLAPI logVertexAttrib2dvARB( GLuint index, const GLdouble *v ) {
	fprintf( glw_state.log_fp, "glVertexAttrib2dvARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib2dvARB( index, v );
}

static void QGLAPI logVertexAttrib2fARB( GLuint index, GLfloat x, GLfloat y ) {
	fprintf( glw_state.log_fp, "glVertexAttrib2fARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib2fARB( index, x, y );
}

static void QGLAPI logVertexAttrib2fvARB( GLuint index, const GLfloat *v ) {
	fprintf( glw_state.log_fp, "glVertexAttrib2fvARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib2fvARB( index, v );
}

static void QGLAPI logVertexAttrib2sARB( GLuint index, GLshort x, GLshort y ) {
	fprintf( glw_state.log_fp, "glVertexAttrib2sARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib2sARB( index, x, y );
}

static void QGLAPI logVertexAttrib2svARB( GLuint index, const GLshort *v ) {
	fprintf( glw_state.log_fp, "glVertexAttrib2svARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib2svARB( index, v );
}

static void QGLAPI logVertexAttrib3dARB( GLuint index, GLdouble x, GLdouble y, GLdouble z ) {
	fprintf( glw_state.log_fp, "glVertexAttrib3dARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib3dARB( index, x, y, z );
}

static void QGLAPI logVertexAttrib3dvARB( GLuint index, const GLdouble *v ) {
	fprintf( glw_state.log_fp, "glVertexAttrib3dvARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib3dvARB( index, v );
}

static void QGLAPI logVertexAttrib3fARB( GLuint index, GLfloat x, GLfloat y, GLfloat z ) {
	fprintf( glw_state.log_fp, "glVertexAttrib3fARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib3fARB( index, x, y, z );
}

static void QGLAPI logVertexAttrib3fvARB( GLuint index, const GLfloat *v ) {
	fprintf( glw_state.log_fp, "glVertexAttrib3fvARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib3fvARB( index, v );
}

static void QGLAPI logVertexAttrib3sARB( GLuint index, GLshort x, GLshort y, GLshort z ) {
	fprintf( glw_state.log_fp, "glVertexAttrib3sARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib3sARB( index, x, y, z );
}

static void QGLAPI logVertexAttrib3svARB( GLuint index, const GLshort *v ) {
	fprintf( glw_state.log_fp, "glVertexAttrib3svARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib3svARB( index, v );
}

static void QGLAPI logVertexAttrib4NbvARB( GLuint index, const GLbyte *v ) {
	fprintf( glw_state.log_fp, "glVertexAttrib4NbvARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib4NbvARB( index, v );
}

static void QGLAPI logVertexAttrib4NivARB( GLuint index, const GLint *v ) {
	fprintf( glw_state.log_fp, "glVertexAttrib4NivARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib4NivARB( index, v );
}

static void QGLAPI logVertexAttrib4NsvARB( GLuint index, const GLshort *v ) {
	fprintf( glw_state.log_fp, "glVertexAttrib4NsvARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib4NsvARB( index, v );
}

static void QGLAPI logVertexAttrib4NubARB( GLuint index, GLubyte x, GLubyte y, GLubyte z, GLubyte w ) {
	fprintf( glw_state.log_fp, "glVertexAttrib4NubARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib4NubARB( index, x, y, z, w );
}

static void QGLAPI logVertexAttrib4NubvARB( GLuint index, const GLubyte *v ) {
	fprintf( glw_state.log_fp, "glVertexAttrib4NubvARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib4NubvARB( index, v );
}

static void QGLAPI logVertexAttrib4NuivARB( GLuint index, const GLuint *v ) {
	fprintf( glw_state.log_fp, "glVertexAttrib4NuivARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib4NuivARB( index, v );
}

static void QGLAPI logVertexAttrib4NusvARB( GLuint index, const GLushort *v ) {
	fprintf( glw_state.log_fp, "glVertexAttrib4NusvARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib4NusvARB( index, v );
}

static void QGLAPI logVertexAttrib4bvARB( GLuint index, const GLbyte *v ) {
	fprintf( glw_state.log_fp, "glVertexAttrib4bvARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib4bvARB( index, v );
}

static void QGLAPI logVertexAttrib4dARB( GLuint index, GLdouble x, GLdouble y, GLdouble z, GLdouble w ) {
	fprintf( glw_state.log_fp, "glVertexAttrib4dARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib4dARB( index, x, y, z, w );
}

static void QGLAPI logVertexAttrib4dvARB( GLuint index, const GLdouble *v ) {
	fprintf( glw_state.log_fp, "glVertexAttrib4dvARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib4dvARB( index, v );
}

static void QGLAPI logVertexAttrib4fARB( GLuint index, GLfloat x, GLfloat y, GLfloat z, GLfloat w ) {
	fprintf( glw_state.log_fp, "glVertexAttrib4fARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib4fARB( index, x, y, z, w );
}

static void QGLAPI logVertexAttrib4fvARB( GLuint index, const GLfloat *v ) {
	fprintf( glw_state.log_fp, "glVertexAttrib4fvARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib4fvARB( index, v );
}

static void QGLAPI logVertexAttrib4ivARB( GLuint index, const GLint *v ) {
	fprintf( glw_state.log_fp, "glVertexAttrib4ivARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib4ivARB( index, v );
}

static void QGLAPI logVertexAttrib4sARB( GLuint index, GLshort x, GLshort y, GLshort z, GLshort w ) {
	fprintf( glw_state.log_fp, "glVertexAttrib4sARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib4sARB( index, x, y, z, w );
}

static void QGLAPI logVertexAttrib4svARB( GLuint index, const GLshort *v ) {
	fprintf( glw_state.log_fp, "glVertexAttrib4svARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib4svARB( index, v );
}

static void QGLAPI logVertexAttrib4ubvARB( GLuint index, const GLubyte *v ) {
	fprintf( glw_state.log_fp, "glVertexAttrib4ubvARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib4ubvARB( index, v );
}

static void QGLAPI logVertexAttrib4uivARB( GLuint index, const GLuint *v ) {
	fprintf( glw_state.log_fp, "glVertexAttrib4uivARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib4uivARB( index, v );
}

static void QGLAPI logVertexAttrib4usvARB( GLuint index, const GLushort *v ) {
	fprintf( glw_state.log_fp, "glVertexAttrib4usvARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttrib4usvARB( index, v );
}

static void QGLAPI logVertexAttribPointerARB( GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const GLvoid *pointer ) {
	fprintf( glw_state.log_fp, "glVertexAttribPointerARB\n" );
	fflush( glw_state.log_fp );
	dllVertexAttribPointerARB( index, size, type, normalized, stride, pointer );
}

static void * WINAPI logwglAllocateMemoryNV( int size, float readfreq, float writefreq, float priority ) {
	fprintf( glw_state.log_fp, "wglAllocateMemoryNV\n" );
	fflush( glw_state.log_fp );
	return dllwglAllocateMemoryNV( size, readfreq, writefreq, priority );
}

static void WINAPI logwglFreeMemoryNV( void *pointer ) {
	fprintf( glw_state.log_fp, "wglFreeMemoryNV\n" );
	fflush( glw_state.log_fp );
	dllwglFreeMemoryNV( pointer );
}

static BOOL WINAPI logwglSwapIntervalEXT( int interval ) {
	fprintf( glw_state.log_fp, "wglSwapIntervalEXT\n" );
	fflush( glw_state.log_fp );
	return dllwglSwapIntervalEXT( interval );
}

static void QGLAPI logMultiTexCoord2fARB( GLenum target, GLfloat s, GLfloat t ) {
	fprintf( glw_state.log_fp, "glMultiTexCoord2fARB\n" );
	fflush( glw_state.log_fp );
	dllMultiTexCoord2fARB( target, s, t );
}

static const char * WINAPI logwglGetExtensionsStringEXT( void ) {
	fprintf( glw_state.log_fp, "wglGetExtensionsStringEXT\n" );
	fflush( glw_state.log_fp );
	return dllwglGetExtensionsStringEXT();
}

static BOOL WINAPI logwglGetPixelFormatAttribivARB( HDC hdc, int iPixelFormat, int iLayerPlane, UINT nAttributes, const int *piAttributes, int *piValues ) {
	fprintf( glw_state.log_fp, "wglGetPixelFormatAttribivARB\n" );
	fflush( glw_state.log_fp );
	return dllwglGetPixelFormatAttribivARB( hdc, iPixelFormat, iLayerPlane, nAttributes, piAttributes, piValues );
}

static BOOL WINAPI logwglGetPixelFormatAttribfvARB( HDC hdc, int iPixelFormat, int iLayerPlane, UINT nAttributes, const int *piAttributes, FLOAT *pfValues ) {
	fprintf( glw_state.log_fp, "wglGetPixelFormatAttribfvARB\n" );
	fflush( glw_state.log_fp );
	return dllwglGetPixelFormatAttribfvARB( hdc, iPixelFormat, iLayerPlane, nAttributes, piAttributes, pfValues );
}

static BOOL WINAPI logwglChoosePixelFormatARB( HDC hdc, const int *piAttribIList, const FLOAT *pfAttribFList, UINT nMaxFormats, int *piFormats, UINT *nNumFormats ) {
	fprintf( glw_state.log_fp, "wglChoosePixelFormatARB\n" );
	fflush( glw_state.log_fp );
	return dllwglChoosePixelFormatARB( hdc, piAttribIList, pfAttribFList, nMaxFormats, piFormats, nNumFormats );
}

static HPBUFFERARB WINAPI logwglCreatePbufferARB( HDC hdc, int iPixelFormat, int iWidth, int iHeight, const int *piAttribList ) {
	fprintf( glw_state.log_fp, "wglCreatePbufferARB\n" );
	fflush( glw_state.log_fp );
	return dllwglCreatePbufferARB( hdc, iPixelFormat, iWidth, iHeight, piAttribList );
}

static HDC WINAPI logwglGetPbufferDCARB( HPBUFFERARB hPbuffer ) {
	fprintf( glw_state.log_fp, "wglGetPbufferDCARB\n" );
	fflush( glw_state.log_fp );
	return dllwglGetPbufferDCARB( hPbuffer );
}

static int WINAPI logwglReleasePbufferDCARB( HPBUFFERARB hPbuffer, HDC hDC ) {
	fprintf( glw_state.log_fp, "wglReleasePbufferDCARB\n" );
	fflush( glw_state.log_fp );
	return dllwglReleasePbufferDCARB( hPbuffer, hDC );
}

static BOOL WINAPI logwglDestroyPbufferARB( HPBUFFERARB hPbuffer ) {
	fprintf( glw_state.log_fp, "wglDestroyPbufferARB\n" );
	fflush( glw_state.log_fp );
	return dllwglDestroyPbufferARB( hPbuffer );
}

static BOOL WINAPI logwglQueryPbufferARB( HPBUFFERARB hPbuffer, int iAttribute, int *piValue ) {
	fprintf( glw_state.log_fp, "wglQueryPbufferARB\n" );
	fflush( glw_state.log_fp );
	return dllwglQueryPbufferARB( hPbuffer, iAttribute, piValue );
}

static BOOL WINAPI logwglBindTexImageARB( HPBUFFERARB hPbuffer, int iBuffer ) {
	fprintf( glw_state.log_fp, "wglBindTexImageARB\n" );
	fflush( glw_state.log_fp );
	return dllwglBindTexImageARB( hPbuffer, iBuffer );
}

static BOOL WINAPI logwglReleaseTexImageARB( HPBUFFERARB hPbuffer, int iBuffer ) {
	fprintf( glw_state.log_fp, "wglReleaseTexImageARB\n" );
	fflush( glw_state.log_fp );
	return dllwglReleaseTexImageARB( hPbuffer, iBuffer );
}

static BOOL WINAPI logwglSetPbufferAttribARB( HPBUFFERARB hPbuffer, const int *piAttribList ) {
	fprintf( glw_state.log_fp, "wglSetPbufferAttribARB\n" );
	fflush( glw_state.log_fp );
	return dllwglSetPbufferAttribARB( hPbuffer, piAttribList );
}

void QGL_EnableLogging( qboolean enable ) {
	static qboolean isEnabled;

	/* Already logging: count r_logFile down one per call, stop at 0. */
	if ( isEnabled && enable ) {
		ri.Cvar_Set( "r_logFile", va( "%d", r_logFile->integer - 1 ) );
		if ( r_logFile->integer ) {
			return;
		}
		enable = qfalse;
	}

	if ( !enable && !isEnabled ) {
		return;
	}

	isEnabled = enable;

	if ( enable ) {
		if ( !glw_state.log_fp ) {
			struct tm  *newtime;
			time_t      aclock;
			char        buffer[1024];
			cvar_t     *basedir;

			time( &aclock );
			newtime = localtime( &aclock );

			asctime( newtime );

			basedir = (cvar_t *)ri.Cvar_Get( "fs_basepath", "", 0 );
			Com_sprintf( buffer, sizeof( buffer ), "%s/gl.log", basedir->string );
			glw_state.log_fp = fopen( buffer, "wt" );

			fprintf( glw_state.log_fp, "%s\n", asctime( newtime ) );
			fflush( glw_state.log_fp );
		}

		/* point them at the log functions */
#define QGL_EXTRA_LOG_GL( n )   if ( qgl##n )  { qgl##n  = log##n;  }
#define QGL_EXTRA_LOG_WGL( n )  if ( qwgl##n ) { qwgl##n = logwgl##n; }
		QGL_LOG_EXT_ENTRIES( QGL_EXTRA_LOG_GL, QGL_EXTRA_LOG_WGL )
#define QGL_CORE_GL( n )    if ( qgl##n )  { qgl##n  = log##n;  }
#define QGL_CORE_WGL( n )   if ( qwgl##n ) { qwgl##n = logwgl##n; }
#include "../renderer/qgl_entries.h"
		QGL_LOG_TAIL_ENTRIES( QGL_EXTRA_LOG_GL, QGL_EXTRA_LOG_WGL )
	} else {
		if ( glw_state.log_fp ) {
			fprintf( glw_state.log_fp, "*** CLOSING LOG ***\n" );
			fclose( glw_state.log_fp );
			glw_state.log_fp = NULL;
		}

		/* restore them */
		QGL_LOG_EXT_ENTRIES( QGL_EXTRA_RESTORE_GL, QGL_EXTRA_RESTORE_WGL )
#define QGL_CORE_GL( n )    qgl##n  = dll##n;
#define QGL_CORE_WGL( n )   qwgl##n = dllwgl##n;
#include "../renderer/qgl_entries.h"
		QGL_LOG_TAIL_ENTRIES( QGL_EXTRA_RESTORE_GL, QGL_EXTRA_RESTORE_WGL )
	}
}
