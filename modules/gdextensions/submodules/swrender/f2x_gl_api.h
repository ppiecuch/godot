/**************************************************************************/
/*  f2x_gl_api.h                                                          */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#ifndef F2X_GL_API_H
#define F2X_GL_API_H

// Fusion2X (thirdparty/swr-fusion2x) hand-defines the entire bare GL ABI
// (glClear, glDrawArrays, ...) as free functions, by the upstream library's
// own design. That collides with anything else in the binary that also
// wants to own those names (notably drivers/gles3+mgl/mgl/gl_core.c, the
// GL-over-Metal translation layer that provides the real, primary GL
// backend) - whichever one the linker happens to pull in first wins for the
// *entire program*, silently turning the other into dead code.
//
// Software rasterizer backends are secondary/testing tools; Metal is the
// primary renderer. Rather than exclude Fusion2X, this file provides its
// GL entry points under an f2x_ prefix instead of the bare GL names, so
// they can never contend for the real GL ABI namespace: nothing here ever
// defines a bare glFoo() at all. static inline because each one is just a
// null check and a one-line forward to the matching F2X_Context method
// (same logic as thirdparty/swr-fusion2x/src/gl.cpp, which this replaces -
// see modules/gdextensions/SCsub's exclusion of its gl.cpp) - too trivial
// to want a separate translation unit for, and static keeps every one of
// them a private symbol of whichever TU includes this header, so there's
// no exported f2x_glFoo symbol to collide with anything either.
//
// Call these f2x_ names directly wherever this submodule needs to drive a
// Fusion2X F2X_Context (currently just swr_fusion2x.cpp); code outside
// this submodule wanting the same thing should do likewise.
//
// Pulls in F2X_Context's declaration (current_context, the methods called
// below) and, transitively, the GLES types (GLenum, GLclampx, GLfixed, ...)
// used in the signatures.
#include "../../thirdparty/swr-fusion2x/src/context.h"

/*
 * The forwarding logic below (null-check current_context, call the
 * identically-named F2X_Context method) is derived from
 * thirdparty/swr-fusion2x/src/gl.cpp:
 *
 * Fusion2X - OpenGL ES-CL 1.0 Implementation
 * Copyright (C) 2008 Markus Trenkwalder
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * Markus Trenkwalder
 * trenki2@gmx.net
 */

static inline void f2x_glActiveTexture(GLenum texture) {
	if (!current_context)
		return;
	current_context->glActiveTexture(texture);
}

static inline void f2x_glAlphaFuncx(GLenum func, GLclampx ref) {
	if (!current_context)
		return;
	current_context->glAlphaFuncx(func, ref);
}

static inline void f2x_glBindTexture(GLenum target, GLuint texture) {
	if (!current_context)
		return;
	current_context->glBindTexture(target, texture);
}

static inline void f2x_glBlendFunc(GLenum sfactor, GLenum dfactor) {
	if (!current_context)
		return;
	current_context->glBlendFunc(sfactor, dfactor);
}

static inline void f2x_glClear(GLbitfield mask) {
	if (!current_context)
		return;
	current_context->glClear(mask);
}

static inline void f2x_glClearColorx(GLclampx red, GLclampx green, GLclampx blue, GLclampx alpha) {
	if (!current_context)
		return;
	current_context->glClearColorx(red, green, blue, alpha);
}

static inline void f2x_glClearDepthx(GLclampx depth) {
	if (!current_context)
		return;
	current_context->glClearDepthx(depth);
}

static inline void f2x_glClearStencil(GLint s) {
	if (!current_context)
		return;
	current_context->glClearStencil(s);
}

static inline void f2x_glClientActiveTexture(GLenum texture) {
	if (!current_context)
		return;
	current_context->glClientActiveTexture(texture);
}

static inline void f2x_glColor4x(GLfixed red, GLfixed green, GLfixed blue, GLfixed alpha) {
	if (!current_context)
		return;
	current_context->glColor4x(red, green, blue, alpha);
}

static inline void f2x_glColorMask(GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha) {
	if (!current_context)
		return;
	current_context->glColorMask(red, green, blue, alpha);
}

static inline void f2x_glColorPointer(GLint size, GLenum type, GLsizei stride, const GLvoid *pointer) {
	if (!current_context)
		return;
	current_context->glColorPointer(size, type, stride, pointer);
}

static inline void f2x_glCompressedTexImage2D(GLenum target, GLint level, GLenum internalformat, GLsizei width, GLsizei height, GLint border, GLsizei imageSize, const GLvoid *data) {
	if (!current_context)
		return;
	current_context->glCompressedTexImage2D(target, level, internalformat, width, height, border, imageSize, data);
}

static inline void f2x_glCompressedTexSubImage2D(GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLsizei imageSize, const GLvoid *data) {
	if (!current_context)
		return;
	current_context->glCompressedTexSubImage2D(target, level, xoffset, yoffset, width, height, format, imageSize, data);
}

static inline void f2x_glCopyTexImage2D(GLenum target, GLint level, GLenum internalformat, GLint x, GLint y, GLsizei width, GLsizei height, GLint border) {
	if (!current_context)
		return;
	current_context->glCopyTexImage2D(target, level, internalformat, x, y, width, height, border);
}

static inline void f2x_glCopyTexSubImage2D(GLenum target, GLint level, GLint xoffset, GLint yoffset, GLint x, GLint y, GLsizei width, GLsizei height) {
	if (!current_context)
		return;
	current_context->glCopyTexSubImage2D(target, level, xoffset, yoffset, x, y, width, height);
}

static inline void f2x_glCullFace(GLenum mode) {
	if (!current_context)
		return;
	current_context->glCullFace(mode);
}

static inline void f2x_glDeleteTextures(GLsizei n, const GLuint *textures) {
	if (!current_context)
		return;
	current_context->glDeleteTextures(n, textures);
}

static inline void f2x_glDepthFunc(GLenum func) {
	if (!current_context)
		return;
	current_context->glDepthFunc(func);
}

static inline void f2x_glDepthMask(GLboolean flag) {
	if (!current_context)
		return;
	current_context->glDepthMask(flag);
}

static inline void f2x_glDepthRangex(GLclampx zNear, GLclampx zFar) {
	if (!current_context)
		return;
	current_context->glDepthRangex(zNear, zFar);
}

static inline void f2x_glDisable(GLenum cap) {
	if (!current_context)
		return;
	current_context->glDisable(cap);
}

static inline void f2x_glDisableClientState(GLenum array) {
	if (!current_context)
		return;
	current_context->glDisableClientState(array);
}

static inline void f2x_glDrawArrays(GLenum mode, GLint first, GLsizei count) {
	if (!current_context)
		return;
	current_context->glDrawArrays(mode, first, count);
}

static inline void f2x_glDrawElements(GLenum mode, GLsizei count, GLenum type, const GLvoid *indices) {
	if (!current_context)
		return;
	current_context->glDrawElements(mode, count, type, indices);
}

static inline void f2x_glEnable(GLenum cap) {
	if (!current_context)
		return;
	current_context->glEnable(cap);
}

static inline void f2x_glEnableClientState(GLenum array) {
	if (!current_context)
		return;
	current_context->glEnableClientState(array);
}

static inline void f2x_glFinish(void) {
	if (!current_context)
		return;
	current_context->glFinish();
}

static inline void f2x_glFlush(void) {
	if (!current_context)
		return;
	current_context->glFlush();
}

static inline void f2x_glFogx(GLenum pname, GLfixed param) {
	if (!current_context)
		return;
	current_context->glFogx(pname, param);
}

static inline void f2x_glFogxv(GLenum pname, const GLfixed *params) {
	if (!current_context)
		return;
	current_context->glFogxv(pname, params);
}

static inline void f2x_glFrontFace(GLenum mode) {
	if (!current_context)
		return;
	current_context->glFrontFace(mode);
}

static inline void f2x_glFrustumx(GLfixed left, GLfixed right, GLfixed bottom, GLfixed top, GLfixed zNear, GLfixed zFar) {
	if (!current_context)
		return;
	current_context->glFrustumx(left, right, bottom, top, zNear, zFar);
}

static inline void f2x_glGenTextures(GLsizei n, GLuint *textures) {
	if (!current_context)
		return;
	current_context->glGenTextures(n, textures);
}

static inline GLenum f2x_glGetError(void) {
	if (!current_context)
		return GL_INVALID_OPERATION;
	return current_context->glGetError();
}

static inline void f2x_glGetIntegerv(GLenum pname, GLint *params) {
	if (!current_context)
		return;
	current_context->glGetIntegerv(pname, params);
}

static inline const GLubyte *f2x_glGetString(GLenum name) {
	if (!current_context)
		return 0;
	return current_context->glGetString(name);
}

static inline void f2x_glHint(GLenum target, GLenum mode) {
	if (!current_context)
		return;
	current_context->glHint(target, mode);
}

static inline void f2x_glLightModelx(GLenum pname, GLfixed param) {
	if (!current_context)
		return;
	current_context->glLightModelx(pname, param);
}

static inline void f2x_glLightModelxv(GLenum pname, const GLfixed *params) {
	if (!current_context)
		return;
	current_context->glLightModelxv(pname, params);
}

static inline void f2x_glLightx(GLenum light, GLenum pname, GLfixed param) {
	if (!current_context)
		return;
	current_context->glLightx(light, pname, param);
}

static inline void f2x_glLightxv(GLenum light, GLenum pname, const GLfixed *params) {
	if (!current_context)
		return;
	current_context->glLightxv(light, pname, params);
}

static inline void f2x_glLineWidthx(GLfixed width) {
	if (!current_context)
		return;
	current_context->glLineWidthx(width);
}

static inline void f2x_glLoadIdentity(void) {
	if (!current_context)
		return;
	current_context->glLoadIdentity();
}

static inline void f2x_glLoadMatrixx(const GLfixed *m) {
	if (!current_context)
		return;
	current_context->glLoadMatrixx(m);
}

static inline void f2x_glLogicOp(GLenum opcode) {
	if (!current_context)
		return;
	current_context->glLogicOp(opcode);
}

static inline void f2x_glMaterialx(GLenum face, GLenum pname, GLfixed param) {
	if (!current_context)
		return;
	current_context->glMaterialx(face, pname, param);
}

static inline void f2x_glMaterialxv(GLenum face, GLenum pname, const GLfixed *params) {
	if (!current_context)
		return;
	current_context->glMaterialxv(face, pname, params);
}

static inline void f2x_glMatrixMode(GLenum mode) {
	if (!current_context)
		return;
	current_context->glMatrixMode(mode);
}

static inline void f2x_glMultMatrixx(const GLfixed *m) {
	if (!current_context)
		return;
	current_context->glMultMatrixx(m);
}

static inline void f2x_glMultiTexCoord4x(GLenum target, GLfixed s, GLfixed t, GLfixed r, GLfixed q) {
	if (!current_context)
		return;
	current_context->glMultiTexCoord4x(target, s, t, r, q);
}

static inline void f2x_glNormal3x(GLfixed nx, GLfixed ny, GLfixed nz) {
	if (!current_context)
		return;
	current_context->glNormal3x(nx, ny, nz);
}

static inline void f2x_glNormalPointer(GLenum type, GLsizei stride, const GLvoid *pointer) {
	if (!current_context)
		return;
	current_context->glNormalPointer(type, stride, pointer);
}

static inline void f2x_glOrthox(GLfixed left, GLfixed right, GLfixed bottom, GLfixed top, GLfixed zNear, GLfixed zFar) {
	if (!current_context)
		return;
	current_context->glOrthox(left, right, bottom, top, zNear, zFar);
}

static inline void f2x_glPixelStorei(GLenum pname, GLint param) {
	if (!current_context)
		return;
	current_context->glPixelStorei(pname, param);
}

static inline void f2x_glPointSizex(GLfixed size) {
	if (!current_context)
		return;
	current_context->glPointSizex(size);
}

static inline void f2x_glPolygonOffsetx(GLfixed factor, GLfixed units) {
	if (!current_context)
		return;
	current_context->glPolygonOffsetx(factor, units);
}

static inline void f2x_glPopMatrix(void) {
	if (!current_context)
		return;
	current_context->glPopMatrix();
}

static inline void f2x_glPushMatrix(void) {
	if (!current_context)
		return;
	current_context->glPushMatrix();
}

static inline void f2x_glReadPixels(GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, GLvoid *pixels) {
	if (!current_context)
		return;
	current_context->glReadPixels(x, y, width, height, format, type, pixels);
}

static inline void f2x_glRotatex(GLfixed angle, GLfixed x, GLfixed y, GLfixed z) {
	if (!current_context)
		return;
	current_context->glRotatex(angle, x, y, z);
}

static inline void f2x_glSampleCoveragex(GLclampx value, GLboolean invert) {
	if (!current_context)
		return;
	current_context->glSampleCoveragex(value, invert);
}

static inline void f2x_glScalex(GLfixed x, GLfixed y, GLfixed z) {
	if (!current_context)
		return;
	current_context->glScalex(x, y, z);
}

static inline void f2x_glScissor(GLint x, GLint y, GLsizei width, GLsizei height) {
	if (!current_context)
		return;
	current_context->glScissor(x, y, width, height);
}

static inline void f2x_glShadeModel(GLenum mode) {
	if (!current_context)
		return;
	current_context->glShadeModel(mode);
}

static inline void f2x_glStencilFunc(GLenum func, GLint ref, GLuint mask) {
	if (!current_context)
		return;
	current_context->glStencilFunc(func, ref, mask);
}

static inline void f2x_glStencilMask(GLuint mask) {
	if (!current_context)
		return;
	current_context->glStencilMask(mask);
}

static inline void f2x_glStencilOp(GLenum fail, GLenum zfail, GLenum zpass) {
	if (!current_context)
		return;
	current_context->glStencilOp(fail, zfail, zpass);
}

static inline void f2x_glTexCoordPointer(GLint size, GLenum type, GLsizei stride, const GLvoid *pointer) {
	if (!current_context)
		return;
	current_context->glTexCoordPointer(size, type, stride, pointer);
}

static inline void f2x_glTexEnvx(GLenum target, GLenum pname, GLfixed param) {
	if (!current_context)
		return;
	current_context->glTexEnvx(target, pname, param);
}

static inline void f2x_glTexEnvxv(GLenum target, GLenum pname, const GLfixed *params) {
	if (!current_context)
		return;
	current_context->glTexEnvxv(target, pname, params);
}

static inline void f2x_glTexImage2D(GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const GLvoid *pixels) {
	if (!current_context)
		return;
	current_context->glTexImage2D(target, level, internalformat, width, height, border, format, type, pixels);
}

static inline void f2x_glTexParameterx(GLenum target, GLenum pname, GLfixed param) {
	if (!current_context)
		return;
	current_context->glTexParameterx(target, pname, param);
}

static inline void f2x_glTexSubImage2D(GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLenum type, const GLvoid *pixels) {
	if (!current_context)
		return;
	current_context->glTexSubImage2D(target, level, xoffset, yoffset, width, height, format, type, pixels);
}

static inline void f2x_glTranslatex(GLfixed x, GLfixed y, GLfixed z) {
	if (!current_context)
		return;
	current_context->glTranslatex(x, y, z);
}

static inline void f2x_glVertexPointer(GLint size, GLenum type, GLsizei stride, const GLvoid *pointer) {
	if (!current_context)
		return;
	current_context->glVertexPointer(size, type, stride, pointer);
}

static inline void f2x_glViewport(GLint x, GLint y, GLsizei width, GLsizei height) {
	if (!current_context)
		return;
	current_context->glViewport(x, y, width, height);
}

#endif // F2X_GL_API_H
