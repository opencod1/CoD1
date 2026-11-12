#ifndef __QGL_CONSTANTS_H__
#define __QGL_CONSTANTS_H__

/*
** OpenGL constants.  qgl.h declares the GL types itself instead of including gl/gl.h.
*/

/* AccumOp */
#define GL_ADD                                       0x0104

/* AlphaFunction */
#define GL_NEVER                                     0x0200
#define GL_LESS                                      0x0201
#define GL_EQUAL                                     0x0202
#define GL_LEQUAL                                    0x0203
#define GL_GREATER                                   0x0204
#define GL_NOTEQUAL                                  0x0205
#define GL_GEQUAL                                    0x0206
#define GL_ALWAYS                                    0x0207

/* AttribMask */
#define GL_DEPTH_BUFFER_BIT                          0x00000100
#define GL_ACCUM_BUFFER_BIT                          0x00000200
#define GL_STENCIL_BUFFER_BIT                        0x00000400
#define GL_COLOR_BUFFER_BIT                          0x00004000

/* BeginMode */
#define GL_LINES                                     0x0001
#define GL_TRIANGLES                                 0x0004
#define GL_TRIANGLE_STRIP                            0x0005
#define GL_QUADS                                     0x0007
#define GL_POLYGON                                   0x0009

/* BlendingFactorDest */
#define GL_ZERO                                      0
#define GL_ONE                                       1
#define GL_SRC_COLOR                                 0x0300
#define GL_ONE_MINUS_SRC_COLOR                       0x0301
#define GL_SRC_ALPHA                                 0x0302
#define GL_ONE_MINUS_SRC_ALPHA                       0x0303
#define GL_DST_ALPHA                                 0x0304
#define GL_ONE_MINUS_DST_ALPHA                       0x0305

/* BlendingFactorSrc */
#define GL_DST_COLOR                                 0x0306
#define GL_ONE_MINUS_DST_COLOR                       0x0307
#define GL_SRC_ALPHA_SATURATE                        0x0308

/* Boolean */
#define GL_TRUE                                      1
#define GL_FALSE                                     0

/* ClipPlaneName */
#define GL_CLIP_PLANE0                               0x3000

/* DataType */
#define GL_BYTE                                      0x1400
#define GL_UNSIGNED_BYTE                             0x1401
#define GL_SHORT                                     0x1402
#define GL_UNSIGNED_SHORT                            0x1403
#define GL_INT                                       0x1404
#define GL_UNSIGNED_INT                              0x1405
#define GL_FLOAT                                     0x1406
#define GL_DOUBLE                                    0x140A

/* DrawBufferMode */
#define GL_NONE                                      0
#define GL_BACK_LEFT                                 0x0402
#define GL_BACK_RIGHT                                0x0403
#define GL_FRONT                                     0x0404
#define GL_BACK                                      0x0405
#define GL_FRONT_AND_BACK                            0x0408

/* ErrorCode */
#define GL_INVALID_ENUM                              0x0500
#define GL_INVALID_VALUE                             0x0501
#define GL_INVALID_OPERATION                         0x0502
#define GL_STACK_OVERFLOW                            0x0503
#define GL_STACK_UNDERFLOW                           0x0504
#define GL_OUT_OF_MEMORY                             0x0505

/* FogMode */
#define GL_EXP                                       0x0800

/* GetTarget */
#define GL_CULL_FACE                                 0x0B44
#define GL_LIGHTING                                  0x0B50
#define GL_LIGHT_MODEL_LOCAL_VIEWER                  0x0B51
#define GL_LIGHT_MODEL_TWO_SIDE                      0x0B52
#define GL_LIGHT_MODEL_AMBIENT                       0x0B53
#define GL_FOG                                       0x0B60
#define GL_FOG_DENSITY                               0x0B62
#define GL_FOG_START                                 0x0B63
#define GL_FOG_END                                   0x0B64
#define GL_FOG_MODE                                  0x0B65
#define GL_FOG_COLOR                                 0x0B66
#define GL_DEPTH_TEST                                0x0B71
#define GL_STENCIL_TEST                              0x0B90
#define GL_NORMALIZE                                 0x0BA1
#define GL_ALPHA_TEST                                0x0BC0
#define GL_BLEND                                     0x0BE2
#define GL_SCISSOR_TEST                              0x0C11
#define GL_FOG_HINT                                  0x0C54
#define GL_ALPHA_SCALE                               0x0D1C
#define GL_MAX_LIGHTS                                0x0D31
#define GL_MAX_TEXTURE_SIZE                          0x0D33
#define GL_TEXTURE_2D                                0x0DE1

/* HintMode */
#define GL_DONT_CARE                                 0x1100

/* LightName */
#define GL_LIGHT0                                    0x4000
#define GL_LIGHT1                                    0x4001
#define GL_LIGHT2                                    0x4002
#define GL_LIGHT3                                    0x4003
#define GL_LIGHT4                                    0x4004
#define GL_LIGHT5                                    0x4005
#define GL_LIGHT6                                    0x4006
#define GL_LIGHT7                                    0x4007

/* LightParameter */
#define GL_AMBIENT                                   0x1200
#define GL_DIFFUSE                                   0x1201
#define GL_SPECULAR                                  0x1202
#define GL_POSITION                                  0x1203
#define GL_SPOT_DIRECTION                            0x1204
#define GL_SPOT_EXPONENT                             0x1205
#define GL_SPOT_CUTOFF                               0x1206
#define GL_CONSTANT_ATTENUATION                      0x1207
#define GL_LINEAR_ATTENUATION                        0x1208
#define GL_QUADRATIC_ATTENUATION                     0x1209

/* MaterialParameter */
#define GL_EMISSION                                  0x1600
#define GL_SHININESS                                 0x1601
#define GL_AMBIENT_AND_DIFFUSE                       0x1602

/* MatrixMode */
#define GL_MODELVIEW                                 0x1700
#define GL_PROJECTION                                0x1701
#define GL_TEXTURE                                   0x1702

/* PixelFormat */
#define GL_STENCIL_INDEX                             0x1901
#define GL_DEPTH_COMPONENT                           0x1902
#define GL_RED                                       0x1903
#define GL_GREEN                                     0x1904
#define GL_BLUE                                      0x1905
#define GL_ALPHA                                     0x1906
#define GL_RGB                                       0x1907
#define GL_RGBA                                      0x1908
#define GL_LUMINANCE                                 0x1909

/* PolygonMode */
#define GL_POINT                                     0x1B00
#define GL_LINE                                      0x1B01
#define GL_FILL                                      0x1B02

/* ShadingModel */
#define GL_SMOOTH                                    0x1D01

/* StencilOp */
#define GL_KEEP                                      0x1E00
#define GL_REPLACE                                   0x1E01
#define GL_INCR                                      0x1E02
#define GL_DECR                                      0x1E03

/* StringName */
#define GL_VENDOR                                    0x1F00
#define GL_RENDERER                                  0x1F01
#define GL_VERSION                                   0x1F02
#define GL_EXTENSIONS                                0x1F03

/* TextureEnvMode */
#define GL_MODULATE                                  0x2100
#define GL_DECAL                                     0x2101

/* TextureEnvParameter */
#define GL_TEXTURE_ENV_MODE                          0x2200
#define GL_TEXTURE_ENV_COLOR                         0x2201

/* TextureEnvTarget */
#define GL_TEXTURE_ENV                               0x2300

/* TextureGenParameter */
#define GL_EYE_PLANE                                 0x2502

/* TextureMagFilter */
#define GL_NEAREST                                   0x2600
#define GL_LINEAR                                    0x2601

/* TextureMinFilter */
#define GL_NEAREST_MIPMAP_NEAREST                    0x2700
#define GL_LINEAR_MIPMAP_NEAREST                     0x2701
#define GL_NEAREST_MIPMAP_LINEAR                     0x2702
#define GL_LINEAR_MIPMAP_LINEAR                      0x2703

/* TextureParameterName */
#define GL_TEXTURE_MAG_FILTER                        0x2800
#define GL_TEXTURE_MIN_FILTER                        0x2801
#define GL_TEXTURE_WRAP_S                            0x2802
#define GL_TEXTURE_WRAP_T                            0x2803

/* TextureWrapMode */
#define GL_REPEAT                                    0x2901

/* polygon_offset */
#define GL_POLYGON_OFFSET_FILL                       0x8037

/* texture */
#define GL_RGB5                                      0x8050
#define GL_RGB8                                      0x8051
#define GL_RGBA4                                     0x8056
#define GL_RGBA8                                     0x8058

/* vertex_array */
#define GL_VERTEX_ARRAY                              0x8074
#define GL_NORMAL_ARRAY                              0x8075
#define GL_COLOR_ARRAY                               0x8076
#define GL_TEXTURE_COORD_ARRAY                       0x8078

/* EXT_bgra */
#define GL_BGR_EXT                                   0x80E0
#define GL_BGRA_EXT                                  0x80E1


/* GL_ARB_multitexture */
#define GL_TEXTURE0_ARB                              0x84C0
#define GL_TEXTURE1_ARB                              0x84C1
#define GL_TEXTURE2_ARB                              0x84C2
#define GL_TEXTURE3_ARB                              0x84C3
#define GL_TEXTURE4_ARB                              0x84C4
#define GL_TEXTURE5_ARB                              0x84C5
#define GL_TEXTURE6_ARB                              0x84C6
#define GL_TEXTURE7_ARB                              0x84C7
#define GL_MAX_TEXTURE_UNITS_ARB                     0x84E2

/* GL_ARB_texture_cube_map */
#define GL_TEXTURE_CUBE_MAP_ARB                      0x8513
#define GL_TEXTURE_CUBE_MAP_POSITIVE_X_ARB           0x8515

/* GL_ARB_texture_env_combine */
#define GL_COMBINE_ARB                               0x8570
#define GL_COMBINE_RGB_ARB                           0x8571
#define GL_COMBINE_ALPHA_ARB                         0x8572
#define GL_SOURCE0_RGB_ARB                           0x8580
#define GL_SOURCE1_RGB_ARB                           0x8581
#define GL_SOURCE2_RGB_ARB                           0x8582
#define GL_SOURCE0_ALPHA_ARB                         0x8588
#define GL_SOURCE1_ALPHA_ARB                         0x8589
#define GL_SOURCE2_ALPHA_ARB                         0x858A
#define GL_OPERAND0_RGB_ARB                          0x8590
#define GL_OPERAND1_RGB_ARB                          0x8591
#define GL_OPERAND2_RGB_ARB                          0x8592
#define GL_OPERAND0_ALPHA_ARB                        0x8598
#define GL_OPERAND1_ALPHA_ARB                        0x8599
#define GL_OPERAND2_ALPHA_ARB                        0x859A
#define GL_RGB_SCALE_ARB                             0x8573
#define GL_ADD_SIGNED_ARB                            0x8574
#define GL_INTERPOLATE_ARB                           0x8575
#define GL_SUBTRACT_ARB                              0x84E7
#define GL_CONSTANT_ARB                              0x8576
#define GL_PRIMARY_COLOR_ARB                         0x8577
#define GL_PREVIOUS_ARB                              0x8578

/* GL_ARB_texture_env_dot3 */
#define GL_DOT3_RGB_ARB                              0x86AE
#define GL_DOT3_RGBA_ARB                             0x86AF

/* GL_ARB_vertex_buffer_object */
#define GL_ARRAY_BUFFER_ARB                          0x8892
#define GL_ELEMENT_ARRAY_BUFFER_ARB                  0x8893
#define GL_READ_ONLY_ARB                             0x88B8
#define GL_WRITE_ONLY_ARB                            0x88B9
#define GL_READ_WRITE_ARB                            0x88BA
#define GL_STREAM_DRAW_ARB                           0x88E0
#define GL_STREAM_READ_ARB                           0x88E1
#define GL_STREAM_COPY_ARB                           0x88E2
#define GL_STATIC_DRAW_ARB                           0x88E4
#define GL_STATIC_READ_ARB                           0x88E5
#define GL_STATIC_COPY_ARB                           0x88E6
#define GL_DYNAMIC_DRAW_ARB                          0x88E8
#define GL_DYNAMIC_READ_ARB                          0x88E9
#define GL_DYNAMIC_COPY_ARB                          0x88EA

/* GL_ARB_vertex_program */
#define GL_VERTEX_PROGRAM_ARB                        0x8620
#define GL_PROGRAM_ERROR_POSITION_ARB                0x864B
#define GL_PROGRAM_ERROR_STRING_ARB                  0x8874
#define GL_PROGRAM_FORMAT_ASCII_ARB                  0x8875

/* GL_ATI_element_array */
#define GL_ELEMENT_ARRAY_ATI                         0x8768

/* GL_ATI_fragment_shader */
#define GL_FRAGMENT_SHADER_ATI                       0x8920
#define GL_REG_0_ATI                                 0x8921
#define GL_CON_0_ATI                                 0x8941
#define GL_MOV_ATI                                   0x8961
#define GL_ADD_ATI                                   0x8963
#define GL_MUL_ATI                                   0x8964
#define GL_SUB_ATI                                   0x8965
#define GL_DOT3_ATI                                  0x8966
#define GL_DOT4_ATI                                  0x8967
#define GL_MAD_ATI                                   0x8968
#define GL_LERP_ATI                                  0x8969
#define GL_CND_ATI                                   0x896A
#define GL_CND0_ATI                                  0x896B
#define GL_DOT2_ADD_ATI                              0x896C
#define GL_SECONDARY_INTERPOLATOR_ATI                0x896D
#define GL_SWIZZLE_STR_ATI                           0x8976
#define GL_SWIZZLE_STQ_ATI                           0x8977
#define GL_SWIZZLE_STR_DR_ATI                        0x8978
#define GL_SWIZZLE_STQ_DQ_ATI                        0x8979
#define GL_RED_BIT_ATI                               0x00000001
#define GL_GREEN_BIT_ATI                             0x00000002
#define GL_BLUE_BIT_ATI                              0x00000004

/* GL_ATI_pn_triangles */
#define GL_MAX_PN_TRIANGLES_TESSELATION_LEVEL_ATI    0x87F1
#define GL_PN_TRIANGLES_POINT_MODE_ATI               0x87F2
#define GL_PN_TRIANGLES_NORMAL_MODE_ATI              0x87F3
#define GL_PN_TRIANGLES_TESSELATION_LEVEL_ATI        0x87F4
#define GL_PN_TRIANGLES_POINT_MODE_LINEAR_ATI        0x87F5
#define GL_PN_TRIANGLES_POINT_MODE_CUBIC_ATI         0x87F6
#define GL_PN_TRIANGLES_NORMAL_MODE_LINEAR_ATI       0x87F7
#define GL_PN_TRIANGLES_NORMAL_MODE_QUADRATIC_ATI    0x87F8

/* GL_ATI_vertex_array_object */
#define GL_STATIC_ATI                                0x8760
#define GL_DYNAMIC_ATI                               0x8761
#define GL_PRESERVE_ATI                              0x8762

/* GL_EXT_rescale_normal */
#define GL_RESCALE_NORMAL_EXT                        0x803A

/* GL_EXT_texture_compression_s3tc */
#define GL_COMPRESSED_RGB_S3TC_DXT1_EXT              0x83F0
#define GL_COMPRESSED_RGBA_S3TC_DXT1_EXT             0x83F1
#define GL_COMPRESSED_RGBA_S3TC_DXT3_EXT             0x83F2
#define GL_COMPRESSED_RGBA_S3TC_DXT5_EXT             0x83F3

/* GL_EXT_texture_env_combine */
#define GL_ADD_SIGNED_EXT                            0x8574
#define GL_INTERPOLATE_EXT                           0x8575
#define GL_CONSTANT_EXT                              0x8576
#define GL_PRIMARY_COLOR_EXT                         0x8577
#define GL_PREVIOUS_EXT                              0x8578

/* GL_EXT_texture_filter_anisotropic */
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT            0x84FF

/* GL_NV_fence */
#define GL_ALL_COMPLETED_NV                          0x84F2

/* GL_NV_fog_distance */
#define GL_FOG_DISTANCE_MODE_NV                      0x855A
#define GL_EYE_RADIAL_NV                             0x855B
#define GL_EYE_PLANE_ABSOLUTE_NV                     0x855C

/* GL_NV_register_combiners */
#define GL_REGISTER_COMBINERS_NV                     0x8522
#define GL_VARIABLE_A_NV                             0x8523
#define GL_CONSTANT_COLOR0_NV                        0x852A
#define GL_CONSTANT_COLOR1_NV                        0x852B
#define GL_PRIMARY_COLOR_NV                          0x852C
#define GL_SECONDARY_COLOR_NV                        0x852D
#define GL_SPARE0_NV                                 0x852E
#define GL_SPARE1_NV                                 0x852F
#define GL_DISCARD_NV                                0x8530
#define GL_E_TIMES_F_NV                              0x8531
#define GL_SPARE0_PLUS_SECONDARY_COLOR_NV            0x8532
#define GL_UNSIGNED_IDENTITY_NV                      0x8536
#define GL_UNSIGNED_INVERT_NV                        0x8537
#define GL_EXPAND_NORMAL_NV                          0x8538
#define GL_EXPAND_NEGATE_NV                          0x8539
#define GL_HALF_BIAS_NORMAL_NV                       0x853A
#define GL_HALF_BIAS_NEGATE_NV                       0x853B
#define GL_SIGNED_IDENTITY_NV                        0x853C
#define GL_SIGNED_NEGATE_NV                          0x853D
#define GL_SCALE_BY_TWO_NV                           0x853E
#define GL_SCALE_BY_FOUR_NV                          0x853F
#define GL_SCALE_BY_ONE_HALF_NV                      0x8540
#define GL_BIAS_BY_NEGATIVE_ONE_HALF_NV              0x8541
#define GL_MAX_GENERAL_COMBINERS_NV                  0x854D
#define GL_NUM_GENERAL_COMBINERS_NV                  0x854E
#define GL_COMBINER0_NV                              0x8550

/* GL_NV_register_combiners2 */
#define GL_PER_STAGE_CONSTANTS_NV                    0x8535

/* GL_NV_texture_shader */
#define GL_RGBA_UNSIGNED_DOT_PRODUCT_MAPPING_NV      0x86D9
#define GL_TEXTURE_SHADER_NV                         0x86DE
#define GL_SHADER_OPERATION_NV                       0x86DF
#define GL_CULL_MODES_NV                             0x86E0
#define GL_PREVIOUS_TEXTURE_INPUT_NV                 0x86E4
#define GL_CONST_EYE_NV                              0x86E5
#define GL_PASS_THROUGH_NV                           0x86E6
#define GL_CULL_FRAGMENT_NV                          0x86E7
#define GL_DEPENDENT_AR_TEXTURE_2D_NV                0x86E9
#define GL_DEPENDENT_GB_TEXTURE_2D_NV                0x86EA
#define GL_DOT_PRODUCT_NV                            0x86EC
#define GL_DOT_PRODUCT_TEXTURE_2D_NV                 0x86EE
#define GL_DOT_PRODUCT_TEXTURE_CUBE_MAP_NV           0x86F0
#define GL_DOT_PRODUCT_DIFFUSE_CUBE_MAP_NV           0x86F1
#define GL_DOT_PRODUCT_REFLECT_CUBE_MAP_NV           0x86F2
#define GL_DOT_PRODUCT_CONST_EYE_REFLECT_CUBE_MAP_NV 0x86F3

/* GL_NV_vertex_array_range */
#define GL_VERTEX_ARRAY_RANGE_NV                     0x851D

/* GL_NV_vertex_array_range2 */
#define GL_VERTEX_ARRAY_RANGE_WITHOUT_FLUSH_NV       0x8533

/* GL_S3_s3tc */
#define GL_RGB4_S3TC                                 0x83A1

/* OpenGL 1.2 */
#define GL_CLAMP_TO_EDGE                             0x812F

#endif
