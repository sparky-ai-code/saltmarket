// The OpenGL functions this game uses. Windows loads them by hand from OpenGL 3.3; Android links OpenGL ES 3.0 directly.
#pragma once
#if defined(__ANDROID__)
#include <GLES3/gl3.h>
#define SM_GLES 1  // the ES path: no timer queries, texture buffers, multisampled textures or border colours
#define GL_FUNCS(X)
#else
#include <GL/glcorearb.h>
#define GL_FUNCS(X) \
    X(GENBUFFERS, GenBuffers) X(BINDBUFFER, BindBuffer) X(BUFFERDATA, BufferData) X(BUFFERSUBDATA, BufferSubData) \
    X(GENVERTEXARRAYS, GenVertexArrays) X(BINDVERTEXARRAY, BindVertexArray) X(ENABLEVERTEXATTRIBARRAY, EnableVertexAttribArray) \
    X(VERTEXATTRIBPOINTER, VertexAttribPointer) X(VERTEXATTRIBIPOINTER, VertexAttribIPointer) \
    X(CREATESHADER, CreateShader) X(SHADERSOURCE, ShaderSource) X(COMPILESHADER, CompileShader) X(GETSHADERIV, GetShaderiv) X(GETSHADERINFOLOG, GetShaderInfoLog) \
    X(CREATEPROGRAM, CreateProgram) X(ATTACHSHADER, AttachShader) X(LINKPROGRAM, LinkProgram) X(GETPROGRAMIV, GetProgramiv) X(GETPROGRAMINFOLOG, GetProgramInfoLog) \
    X(USEPROGRAM, UseProgram) X(DELETESHADER, DeleteShader) X(GETUNIFORMLOCATION, GetUniformLocation) X(UNIFORM1I, Uniform1i) X(UNIFORM1F, Uniform1f) X(UNIFORM2F, Uniform2f) \
    X(UNIFORM3F, Uniform3f) X(UNIFORM4F, Uniform4f) X(UNIFORM4FV, Uniform4fv) X(UNIFORMMATRIX4FV, UniformMatrix4fv) \
    X(GENTEXTURES, GenTextures) X(DELETETEXTURES, DeleteTextures) X(BINDTEXTURE, BindTexture) X(ACTIVETEXTURE, ActiveTexture) X(TEXPARAMETERI, TexParameteri) X(TEXPARAMETERF, TexParameterf) \
    X(TEXPARAMETERFV, TexParameterfv) X(TEXIMAGE2D, TexImage2D) X(TEXIMAGE3D, TexImage3D) X(TEXSUBIMAGE3D, TexSubImage3D) X(GENERATEMIPMAP, GenerateMipmap) \
    X(GENFRAMEBUFFERS, GenFramebuffers) X(DELETEFRAMEBUFFERS, DeleteFramebuffers) X(BINDFRAMEBUFFER, BindFramebuffer) X(FRAMEBUFFERTEXTURE2D, FramebufferTexture2D) X(FRAMEBUFFERTEXTURELAYER, FramebufferTextureLayer) \
    X(FRAMEBUFFERRENDERBUFFER, FramebufferRenderbuffer) X(CHECKFRAMEBUFFERSTATUS, CheckFramebufferStatus) X(BLITFRAMEBUFFER, BlitFramebuffer) X(DRAWBUFFERS, DrawBuffers) X(READBUFFER, ReadBuffer) X(READPIXELS, ReadPixels) X(PIXELSTOREI, PixelStorei) \
    X(GENRENDERBUFFERS, GenRenderbuffers) X(DELETERENDERBUFFERS, DeleteRenderbuffers) X(BINDRENDERBUFFER, BindRenderbuffer) X(RENDERBUFFERSTORAGE, RenderbufferStorage) X(RENDERBUFFERSTORAGEMULTISAMPLE, RenderbufferStorageMultisample) \
    X(ENABLE, Enable) X(DISABLE, Disable) X(BLENDFUNC, BlendFunc) X(DEPTHFUNC, DepthFunc) X(DEPTHMASK, DepthMask) X(CULLFACE, CullFace) X(COLORMASK, ColorMask) \
    X(POLYGONOFFSET, PolygonOffset) X(VIEWPORT, Viewport) X(CLEAR, Clear) X(CLEARCOLOR, ClearColor) X(DRAWARRAYS, DrawArrays) X(DRAWELEMENTSINSTANCED, DrawElementsInstanced) \
    X(GETSTRING, GetString) X(GETINTEGERV, GetIntegerv) X(GETFLOATV, GetFloatv) X(GETERROR, GetError) X(GENQUERIES, GenQueries) X(BEGINQUERY, BeginQuery) X(ENDQUERY, EndQuery) \
    X(GETQUERYOBJECTUI64V, GetQueryObjectui64v) X(QUERYCOUNTER, QueryCounter) \
    X(VERTEXATTRIBDIVISOR, VertexAttribDivisor) X(BINDBUFFERBASE, BindBufferBase) X(GETUNIFORMBLOCKINDEX, GetUniformBlockIndex) X(UNIFORMBLOCKBINDING, UniformBlockBinding) X(TEXSUBIMAGE2D, TexSubImage2D)
#define X(u, n) extern PFNGL##u##PROC gl##n;
GL_FUNCS(X)
#undef X
#endif
