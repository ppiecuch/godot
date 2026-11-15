/**************************************************************************/
/*  pixel_format.c                                                       */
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

/*
 * Copyright (C) Michael Larson on 1/6/2022
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 * pixel_format.c
 * MGL
 *
 * GL format/type -> MTLPixelFormat resolution, adapted from upstream MGL's
 * pixel_utils.c (only mtlPixelFormatForGLFormatType; that file's other
 * conversion/blit helpers aren't needed yet by this fork).
 *
 * This translation unit is plain C and deliberately does not import
 * <Metal/Metal.h> (it pulls in Foundation's Objective-C declarations, which
 * plain C can't compile) - consistent with how the rest of mgl/ keeps Metal
 * specifics behind opaque void* fields and leaves the .mm layer to touch the
 * Metal API directly. The MTLPixelFormat values below are Apple's published,
 * stable enum values (see <Metal/MTLPixelFormat.h>), returned as GLuint.
 */

#include <assert.h>

#include "GL/glcorearb.h"

GLuint mtlPixelFormatForGLFormatType(GLenum gl_format, GLenum gl_type) {
	switch (gl_type) {
		case GL_UNSIGNED_BYTE:
			switch (gl_format) {
				case GL_RED:
					return 13;
				case GL_RG:
					return 33;
				case GL_RGBA:
					return 70;
				default:
					return 0;
			}
			break;

		case GL_BYTE:
			switch (gl_format) {
				case GL_RED:
					return 14;
				case GL_RG:
					return 34;
				case GL_RGBA:
					return 74;
				default:
					return 0;
			}
			break;

		case GL_UNSIGNED_SHORT:
			switch (gl_format) {
				case GL_RED:
					return 23;
				case GL_RG:
					return 63;
				case GL_RGBA:
					return 113;
				default:
					return 0;
			}
			break;

		case GL_SHORT:
			switch (gl_format) {
				case GL_RED:
					return 24;
				case GL_RG:
					return 64;
				case GL_RGBA:
					return 114;
				default:
					return 0;
			}
			break;

		case GL_UNSIGNED_INT:
			switch (gl_format) {
				case GL_RED:
					return 53;
				case GL_RG:
					return 103;
				case GL_RGBA:
					return 123;
				case GL_BGRA:
					return 123;
				default:
					return 0;
			}
			break;

		case GL_INT:
			switch (gl_format) {
				case GL_RED:
					return 53;
				case GL_RG:
					return 103;
				case GL_RGBA:
					return 123;
				default:
					return 0;
			}
			break;

		case GL_FLOAT:
			switch (gl_format) {
				case GL_RED:
					return 55;
				case GL_RG:
					return 105;
				case GL_RGBA:
					return 125;
				case GL_DEPTH_COMPONENT:
					return 252;
				case GL_DEPTH_STENCIL:
					return 255;

				default:
					return 0;
			}
			break;

		case GL_UNSIGNED_BYTE_3_3_2:
			return 0;

		case GL_UNSIGNED_BYTE_2_3_3_REV:
			return 0;

		case GL_UNSIGNED_SHORT_5_6_5:
			return 40;

		case GL_UNSIGNED_SHORT_5_6_5_REV:
			return 41;

		case GL_UNSIGNED_SHORT_4_4_4_4:
		case GL_UNSIGNED_SHORT_4_4_4_4_REV:
		case GL_UNSIGNED_SHORT_5_5_5_1:
		case GL_UNSIGNED_SHORT_1_5_5_5_REV:
			return 0;

		case GL_UNSIGNED_INT_8_8_8_8:
			return 70;

		case GL_UNSIGNED_INT_8_8_8_8_REV:
			return 80;

		case GL_UNSIGNED_INT_10_10_10_2:
			return 90;

		case GL_UNSIGNED_INT_2_10_10_10_REV:
			return 94;
			return 0;

		default:
			assert(0);
	}
}
