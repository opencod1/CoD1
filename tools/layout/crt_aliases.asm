; C-callable names for runtime entry points the C tree reaches (CodMP.exe, VC7 build).
;
; LINK 7.0 has no /ALTERNATENAME, and C cannot spell a decorated C++ name, so each
; ALIAS below is a COFF weak external (like OLDNAMES.LIB's): an otherwise undefined
; C name resolves to the library function itself -- no thunk, no extra code.
; tools/vc7/build.py implibs() assembles this file into vc7_crt_aliases.lib, which
; qcommon/crt_thunks.c names with #pragma comment(lib); a member is only pulled
; when a C unit references one of these names.  The modern build compiles the C
; fallbacks in qcommon/crt_thunks.c instead.
.386
.model flat

; C names for two CRT functions the tree calls.
EXTERN _atoi:PROC
ALIAS <_Q_atoi> = <_atoi>                   ; atox.obj atoi (jmp _atol), 0x00525445
EXTERN _qsort:PROC
ALIAS <_qsort_m> = <_qsort>                 ; qsort.obj qsort, 0x00526580

; operator new (LIBCMT new.obj: _nh_malloc(size, 1)), retail 0x00528637; the
; effects/StringEd STL allocators call it (malloc has a different new-handler mode).
EXTERN ??2@YAPAXI@Z:PROC
ALIAS <_crt_operator_new> = <??2@YAPAXI@Z>

; std::_String_base::_Xran / _Xlen (LIBCPMT string.obj), retail 0x00536DB0 /
; 0x00536DF0: throw std::out_of_range("invalid string position") /
; std::length_error("string too long").  Const member functions that ignore
; this, so a plain `call` from C is the retail call sequence.
EXTERN ?_Xran@_String_base@std@@QBEXXZ:PROC
ALIAS <_std_String_base_Xran> = <?_Xran@_String_base@std@@QBEXXZ>
EXTERN ?_Xlen@_String_base@std@@QBEXXZ:PROC
ALIAS <_std_String_base_Xlen> = <?_Xlen@_String_base@std@@QBEXXZ>

; std::exception (LIBCMT stdexcpt.obj), retail 0x0052843A..0x005285A8, under the
; names retail's IDB and EffectsCore/fx_unassigned.cpp give them (that unit still
; carries file-local C copies; declared extern with these signatures, its calls
; reach the library members).  The members are __thiscall; a __fastcall C
; declaration with an unused edx slot before the stack arguments is the same ABI:
;   void *__fastcall exception__exception_void_( void *self );                 ctor
;   void *__fastcall exception__exception_exception( void *self, int unusedEdx,
;                                                     const void *other );        copy ctor
;   void  __fastcall exception___exception_void_( void *self );                dtor
;   void *__fastcall exception___scalar( void *self, FxCrtDeletingFlags flags ); scalar deleting dtor
;   const char *__fastcall exception__what( const void *self );
;   extern const FxStdVfn fxStdExceptionVftable[2];                            exception::`vftable'
EXTERN ??0exception@@QAE@XZ:PROC
ALIAS <@exception__exception_void_@4> = <??0exception@@QAE@XZ>                 ; 0x0052843A
EXTERN ??0exception@@QAE@ABV0@@Z:PROC
ALIAS <@exception__exception_exception@12> = <??0exception@@QAE@ABV0@@Z>      ; 0x00528488
EXTERN ??1exception@@UAE@XZ:PROC
ALIAS <@exception___exception_void_@4> = <??1exception@@UAE@XZ>                ; 0x005284D2
EXTERN ??_Gexception@@UAEPAXI@Z:PROC
ALIAS <@exception___scalar@8> = <??_Gexception@@UAEPAXI@Z>                     ; 0x005285A8
EXTERN ?what@exception@@UBEPBDXZ:PROC
ALIAS <@exception__what@4> = <?what@exception@@UBEPBDXZ>                       ; 0x005284E8
EXTERN ??_7exception@@6B@:ABS
ALIAS <_fxStdExceptionVftable> = <??_7exception@@6B@>                          ; .rdata 0x0053D720

END
