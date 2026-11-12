#ifndef __CL_CINEMATIC_H__
#define __CL_CINEMATIC_H__

#define MAX_VIDEO_HANDLES   16

#define ROQ_FILE            0x1084
#define ROQ_QUAD            0x1000
#define ROQ_QUAD_INFO       0x1001
#define ROQ_CODEBOOK        0x1002
#define ROQ_QUAD_VQ         0x1011
#define ROQ_QUAD_JPEG       0x1012
#define ROQ_QUAD_HANG       0x1013
#define ROQ_PACKET          0x1030
#define ZA_SOUND_MONO       0x1020
#define ZA_SOUND_STEREO     0x1021

#define MAXSIZE             8
#define MINSIZE             4

#define DEFAULT_CIN_WIDTH   512
#define DEFAULT_CIN_HEIGHT  512

#define LETTERBOX_OFFSET    105

#define CIN_system          1
#define CIN_loop            2
#define CIN_hold            4
#define CIN_silent          8
#define CIN_shader          16
#define CIN_letterbox       32

typedef struct {
	byte linbuf[2097152];
	byte file[65536];
	short sqrTable[256];

	unsigned int mcomp[256];
	byte *qStatus[2][32768];

	long oldXOff, oldYOff, oldysize, oldxsize;

	int currentHandle;
} cinematics_t;

typedef struct {
	char			fileName[MAX_OSPATH];
	int				CIN_WIDTH, CIN_HEIGHT;
	int				xpos, ypos, width, height;
	qboolean		looping, holdAtEnd, dirty, alterGameState, silent, shader;
	qboolean		letterBox;
	qboolean		soundStarted;
	fileHandle_t				iFile;
	e_status		status;
	unsigned int	startTime;
	unsigned int	lastAdvanceTime;
	unsigned int	lastTime;
	long			tfps;
	long			RoQPlayed;
	long			ROQSize;
	unsigned int	RoQFrameSize;
	long			onQuad;
	long			numQuads;
	long			samplesPerLine;
	unsigned int	roq_id;
	long			screenDelta;

	void			( *VQ0 )( byte *status, void *qdata );
	void			( *VQ1 )( byte *status, void *qdata );
	void			( *VQNormal )( byte *status, void *qdata );
	void			( *VQBuffer )( byte *status, void *qdata );

	long			samplesPerPixel;
	byte			*gray;
	unsigned int	xsize, ysize, maxsize, minsize;

	qboolean		half, smootheddouble;
	qboolean			inMemory;
	long			normalBuffer0;
	long			roq_flags;
	long			roqF0;
	long			roqF1;
	long			t[2];
	long			roqFPS;
	int				playonwalls;
	byte			*buf;
	long			drawX, drawY;
} cin_cache;

#endif
