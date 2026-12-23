// The OpenGL functions this game uses, loaded by hand.
#pragma once
#include <GL/glcorearb.h>
#define GL_FUNCS(X) \
    X(GENBUFFERS, GenBuffers) X(BINDBUFFER, BindBuffer) X(BUFFERDATA, BufferData) X(BUFFERSUBDATA, BufferSubData) X(BINDBUFFERBASE, BindBufferBase) \
    X(GENVERTEXARRAYS, GenVertexArrays) X(BINDVERTEXARRAY, BindVertexArray) X(ENABLEVERTEXATTRIBARRAY, EnableVertexAttribArray) \
    X(VERTEXATTRIBPOINTER, VertexAttribPointer) X(VERTEXATTRIBIPOINTER, VertexAttribIPointer) X(VERTEXATTRIBDIVISOR, VertexAttribDivisor) \
    X(CREATESHADER, CreateShader) X(SHADERSOURCE, ShaderSource) X(COMPILESHADER, CompileShader) X(GETSHADERIV, GetShaderiv) X(GETSHADERINFOLOG, GetShaderInfoLog) \
    X(CREATEPROGRAM, CreateProgram) X(ATTACHSHADER, AttachShader) X(LINKPROGRAM, LinkProgram) X(GETPROGRAMIV, GetProgramiv) X(GETPROGRAMINFOLOG, GetProgramInfoLog) \
    X(USEPROGRAM, UseProgram) X(DELETESHADER, DeleteShader) X(GETUNIFORMLOCATION, GetUniformLocation) X(UNIFORM1I, Uniform1i) X(UNIFORM1F, Uniform1f) X(UNIFORM2F, Uniform2f) \
    X(UNIFORM3F, Uniform3f) X(UNIFORM4F, Uniform4f) X(UNIFORM4FV, Uniform4fv) X(UNIFORMMATRIX4FV, UniformMatrix4fv) \
    X(GENTEXTURES, GenTextures) X(DELETETEXTURES, DeleteTextures) X(BINDTEXTURE, BindTexture) X(ACTIVETEXTURE, ActiveTexture) X(TEXPARAMETERI, TexParameteri) X(TEXPARAMETERF, TexParameterf) \
    X(TEXPARAMETERFV, TexParameterfv) X(TEXIMAGE2D, TexImage2D) X(TEXIMAGE3D, TexImage3D) X(TEXSUBIMAGE3D, TexSubImage3D) X(TEXIMAGE2DMULTISAMPLE, TexImage2DMultisample) X(GENERATEMIPMAP, GenerateMipmap) \
    X(GENFRAMEBUFFERS, GenFramebuffers) X(DELETEFRAMEBUFFERS, DeleteFramebuffers) X(BINDFRAMEBUFFER, BindFramebuffer) X(FRAMEBUFFERTEXTURE2D, FramebufferTexture2D) X(FRAMEBUFFERTEXTURELAYER, FramebufferTextureLayer) \
    X(CHECKFRAMEBUFFERSTATUS, CheckFramebufferStatus) X(BLITFRAMEBUFFER, BlitFramebuffer) X(DRAWBUFFER, DrawBuffer) X(READBUFFER, ReadBuffer) X(READPIXELS, ReadPixels) X(PIXELSTOREI, PixelStorei) \
    X(ENABLE, Enable) X(DISABLE, Disable) X(BLENDFUNC, BlendFunc) X(BLENDFUNCSEPARATE, BlendFuncSeparate) X(DEPTHFUNC, DepthFunc) X(DEPTHMASK, DepthMask) X(CULLFACE, CullFace) X(COLORMASK, ColorMask) \
    X(POLYGONOFFSET, PolygonOffset) X(VIEWPORT, Viewport) X(CLEAR, Clear) X(CLEARCOLOR, ClearColor) X(DRAWARRAYS, DrawArrays) X(DRAWELEMENTSINSTANCEDBASEVERTEX, DrawElementsInstancedBaseVertex) X(TEXBUFFER, TexBuffer) \
    X(GETSTRING, GetString) X(GETINTEGERV, GetIntegerv) X(GETFLOATV, GetFloatv) X(GETERROR, GetError) X(GENQUERIES, GenQueries) X(BEGINQUERY, BeginQuery) X(ENDQUERY, EndQuery) X(GETQUERYOBJECTUI64V, GetQueryObjectui64v) X(FINISH, Finish) X(QUERYCOUNTER, QueryCounter)
#define X(u, n) extern PFNGL##u##PROC gl##n;
GL_FUNCS(X)
#undef X
