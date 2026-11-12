/*****************************************************************************
 * name:		l_script.h
 *
 * desc:		lexicographical parser
 *
 * Also holds the pre compiler's source_t and its PC_* entry points.
 *
 *****************************************************************************/

#ifndef __L_SCRIPT_H__
#define __L_SCRIPT_H__

#define MAX_TOKEN 1024

/* script flags */
#define SCFL_NOERRORS               0x0001
#define SCFL_NOWARNINGS             0x0002
#define SCFL_NOSTRINGWHITESPACES    0x0004
#define SCFL_NOSTRINGESCAPECHARS    0x0008
#define SCFL_PRIMITIVE              0x0010
#define SCFL_NOBINARYNUMBERS        0x0020
#define SCFL_NONUMBERVALUES         0x0040

/* token types */
#define TT_STRING           1
#define TT_LITERAL          2
#define TT_NUMBER           3
#define TT_NAME             4
#define TT_PUNCTUATION      5

/* number sub type */
#define TT_DECIMAL     0x0008
#define TT_HEX         0x0100
#define TT_OCTAL       0x0200
#define TT_BINARY      0x0400
#define TT_FLOAT       0x0800
#define TT_INTEGER     0x1000
#define TT_LONG        0x2000
#define TT_UNSIGNED    0x4000

/* punctuation sub types */
#define P_RSHIFT_ASSIGN     1
#define P_LSHIFT_ASSIGN     2
#define P_PARMS             3
#define P_PRECOMPMERGE      4
#define P_LOGIC_AND         5
#define P_LOGIC_OR          6
#define P_LOGIC_GEQ         7
#define P_LOGIC_LEQ         8
#define P_LOGIC_EQ          9
#define P_LOGIC_UNEQ        10
#define P_MUL_ASSIGN        11
#define P_DIV_ASSIGN        12
#define P_MOD_ASSIGN        13
#define P_ADD_ASSIGN        14
#define P_SUB_ASSIGN        15
#define P_INC               16
#define P_DEC               17
#define P_BIN_AND_ASSIGN    18
#define P_BIN_OR_ASSIGN     19
#define P_BIN_XOR_ASSIGN    20
#define P_RSHIFT            21
#define P_LSHIFT            22
#define P_POINTERREF        23
#define P_CPP1              24
#define P_CPP2              25
#define P_MUL               26
#define P_DIV               27
#define P_MOD               28
#define P_ADD               29
#define P_SUB               30
#define P_ASSIGN            31
#define P_BIN_AND           32
#define P_BIN_OR            33
#define P_BIN_XOR           34
#define P_BIN_NOT           35
#define P_LOGIC_NOT         36
#define P_LOGIC_GREATER     37
#define P_LOGIC_LESS        38
#define P_REF               39
#define P_COMMA             40
#define P_SEMICOLON         41
#define P_COLON             42
#define P_QUESTIONMARK      43
#define P_PARENTHESESOPEN   44
#define P_PARENTHESESCLOSE  45
#define P_BRACEOPEN         46
#define P_BRACECLOSE        47
#define P_SQBRACKETOPEN     48
#define P_SQBRACKETCLOSE    49
#define P_BACKSLASH         50
#define P_PRECOMP           51
#define P_DOLLAR            52

typedef struct token_s {
	char string[MAX_TOKEN];         /* available token */
	int type;                       /* last read token type */
	int subtype;                    /* last read token sub type */
	unsigned long intvalue;         /* integer value */
	long double floatvalue;              /* floating point value */
	char *whitespace_p;             /* start of white space before token */
	char *endwhitespace_p;          /* end of white space before token */
	int line;                       /* line the token was on */
	int linescrossed;               /* lines crossed in white space */
	struct token_s *next;           /* next token in chain */
} token_t;

typedef struct punctuation_s {
	char *p;                        /* punctuation character(s) */
	int n;                          /* punctuation indication */
	struct punctuation_s *next;     /* next punctuation */
} punctuation_t;

/* the default C/C++ punctuation set */
extern struct punctuation_s default_punctuations[];

typedef struct script_s {
	char filename[260];             /* file name of the script */
	char *buffer;                   /* buffer containing the script */
	char *script_p;                 /* current pointer in the script */
	char *end_p;                    /* pointer to the end of the script */
	char *lastscript_p;             /* script pointer before reading token */
	char *whitespace_p;             /* begin of the white space */
	char *endwhitespace_p;          /* end of the white space */
	int length;                     /* length of the script in bytes */
	int line;                       /* current line in script */
	int lastline;                   /* line before reading token */
	int tokenavailable;             /* set by UnreadLastToken */
	int flags;                      /* several script flags */
	punctuation_t *punctuations;    /* the punctuations used in the script */
	punctuation_t **punctuationtable;
	token_t token;                  /* available token */
	struct script_s *next;          /* next script in a chain */
} script_t;

/* macro definitions */
typedef struct define_s {
	char *name;                     /* define name */
	int flags;                      /* define flags */
	int builtin;                    /* > 0 if builtin define */
	int numparms;                   /* number of define parameters */
	token_t *parms;                 /* define parameters */
	token_t *tokens;                /* macro tokens (possibly containing parm tokens) */
	struct define_s *next;          /* next defined macro in a list */
	struct define_s *hashnext;      /* next define in the hash chain */
} define_t;

/* indents, used for conditional compilation directives:
 * #if, #else, #elif, #ifdef, #ifndef */
typedef struct indent_s {
	int type;                       /* indent type */
	int skip;                       /* true if skipping current indent */
	script_t *script;               /* script the indent was in */
	struct indent_s *next;          /* next indent on the indent stack */
} indent_t;

/* source file */
typedef struct source_s {
	char filename[260];             /* file name of the script */
	char includepath[260];          /* path to include files */
	punctuation_t *punctuations;    /* punctuations to use */
	script_t *scriptstack;          /* stack with scripts of the source */
	token_t *tokens;                /* tokens to read first */
	define_t *defines;              /* list with macro definitions */
	define_t **definehash;          /* hash chain with defines */
	indent_t *indentstack;          /* stack with indents */
	int skip;                       /* > 0 if skipping conditional code */
	token_t token;                  /* last read token */
} source_t;

#define MAX_SOURCEFILES 64
#define MAX_DEFINEPARMS 128

/* add a globals define that will be added to all opened sources */
int PC_AddGlobalDefine( const char *string );

/* l_script.c -- the file loader beneath the pre compiler */
script_t *LoadScriptFile( const char *filename );
/* l_precomp.c -- the directive readers and the source handle interface */
int PC_ReadDirective( void *source );
int PC_ReadDollarDirective( void *source );
source_t *LoadSourceFile( const char *filename );
int PC_LoadSourceHandle( const char *filename );
int PC_FreeSourceHandle( int handle );
int PC_ReadTokenHandle( int handle, pc_token_t *pc_token );
int PC_SourceFileAndLine( int handle, char *filename, int *line );
void PC_CheckOpenSourceHandles( void );

/* l_script.c -- the tokenizer */
void    PS_CreatePunctuationTable( script_t *script, punctuation_t *punctuations );
char   *PunctuationFromNum( script_t *script, int num );
void QDECL ScriptError( script_t *script, char *str, ... );
void QDECL ScriptWarning( script_t *script, char *str, ... );
void    SetScriptPunctuations( script_t *script, punctuation_t *p );
int     PS_ReadWhiteSpace( script_t *script );
int     PS_ReadEscapeCharacter( script_t *script, char *ch );
int     PS_ReadString( script_t *script, token_t *token, int quote );
int     PS_ReadName( script_t *script, token_t *token );
void    NumberValue( char *string, int subtype, unsigned long *intvalue, long double *floatvalue );
int     PS_ReadNumber( script_t *script, token_t *token );
int     PS_ReadLiteral( script_t *script, token_t *token );
int     PS_ReadPunctuation( script_t *script, token_t *token );
int     PS_ReadPrimitive( script_t *script, token_t *token );
int     PS_ReadToken( script_t *script, token_t *token );
int     PS_ExpectTokenString( script_t *script, char *string );
int     PS_ExpectTokenType( script_t *script, int type, int subtype, token_t *token );
int     PS_ExpectAnyToken( script_t *script, token_t *token );
int     PS_CheckTokenString( script_t *script, char *string );
int     PS_CheckTokenType( script_t *script, int type, int subtype, token_t *token );
int     PS_SkipUntilString( script_t *script, char *string );
void    PS_UnreadLastToken( script_t *script );
void    PS_UnreadToken( script_t *script, token_t *token );
char    PS_NextWhiteSpaceChar( script_t *script );
double  ReadSignedFloat( script_t *script );
signed long int ReadSignedInt( script_t *script );
void    SetScriptFlags( script_t *script, int flags );
int     GetScriptFlags( script_t *script );
void    ResetScript( script_t *script );
int     EndOfScript( script_t *script );
int     NumLinesCrossed( script_t *script );
int     ScriptSkipTo( script_t *script, char *value );
script_t *LoadScriptMemory( char *ptr, int length, char *name );
void    FreeScript( script_t *script );
void    PS_SetBaseFolder( char *path );

/* remove any leading and trailing double / single quotes from the token */
void    StripDoubleQuotes( char *string );
void    StripSingleQuotes( char *string );

/* the base folder to load files from */
extern char pc_baseFolder[64];

#endif /* __L_SCRIPT_H__ */
