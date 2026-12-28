/* $Id: sdl_utils.cpp 47608 2010-11-21 01:56:29Z shadowmaster $ */
/*
   Copyright (C) 2003 - 2010 by David White <dave@whitevine.net>


   This program is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2 of the License, or
   (at your option) any later version.
   This program is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY.

   See the COPYING file for more details.
*/

/**
 *  @file
 *  Support-routines for the SDL-graphics-library.
 */

#include "rose_global.hpp"

#include <SDL_image.h>
#include "rose_sdl_utils.hpp"
#include "rose_string_utils_dll.hpp"
#include "rose_config_3rdparty.hpp"
#include "rose_font.hpp"
#include "rose_filesystem_dll.hpp"

#include <algorithm>
#include <cassert>
#include <cstring>
#include <iostream>

#include <opencv2/imgproc.hpp>


// const SDL_Rect empty_rect = {0, 0, 0, 0};

// as if valid rect, x or y maybe negative.
// const SDL_Rect null_rect = {0, 0, -1, -1};

void posix_touch_i32(int x, int y, int* min_x, int* min_y, int* max_x, int* max_y)
{
    *min_x = SDL_min(x, *min_x);
    *min_y = SDL_min(y, *min_y);
    *max_x = SDL_max(x, *max_x);
    *max_y = SDL_max(y, *max_y);
}

fget_sdl_window rose_get_sdl_window = nullptr;

#define SDL_APPMOUSEFOCUS	0x01
#define SDL_APPINPUTFOCUS	0x02
#define SDL_APPACTIVE		0x04

static Uint8 SDL_GetAppState(SDL_Window* window)
{
    Uint8 state = 0;
    Uint32 flags = 0;

	flags = SDL_GetWindowFlags(window);
	// as if minimized into task_bar of windows, flags include SDL_WINDOW_SHOWN.
	// in order to cut down consume, I think minimized app isn't in active.
    if ((flags & SDL_WINDOW_SHOWN) && !(flags & SDL_WINDOW_MINIMIZED)) {
        state |= SDL_APPACTIVE;
    }
    if (flags & SDL_WINDOW_INPUT_FOCUS) {
        state |= SDL_APPINPUTFOCUS;
    }
    if (flags & SDL_WINDOW_MOUSE_FOCUS) {
        state |= SDL_APPMOUSEFOCUS;
    }
    return state;
}

bool is_cpu_saver()
{
	SDL_Window* sdl_window = rose_get_sdl_window();
	VALIDATE(sdl_window != nullptr, null_str);
	return (SDL_GetAppState(sdl_window) & SDL_APPACTIVE) == 0;
}

int posix_align_ceil2(int dividend, int divisor)
{
	int remainer = dividend % divisor;
	return dividend + (remainer != 0? divisor - remainer: 0);
}

void surface::sdl_add_ref(SDL_Surface *surf)
{
	if (surf != NULL) {
		++surf->refcount;
	}
}

surface::surface(const cv::Mat& mat, int pitch)
	: surface_(nullptr)
	, mat_(nullptr)
{
	// why require 'mat.u != nullptr'?
	//  if mat.u is nullptr, mean mat.data is allocated by other object, for example tsurface_2_mat_lock.mat.
	//  this memory of mat'data is unsafce.
	// if you want to imwrite(const cv::mat& mat), maybe use below statement:
	// imwrite(mat.u == nullptr? mat.clone(): mat, "1-raw.png");
	const int channels = mat.channels();
	VALIDATE(mat.cols >0 && mat.rows > 0 && (channels == 3 || channels == 4) && mat.u != nullptr, null_str);
	if (pitch == nposm) {
		pitch = channels * mat.cols;
	}
	VALIDATE(pitch >= channels * mat.cols, null_str);

	if (channels == 4) {
		surface_ = SDL_CreateRGBSurfaceFrom(mat.data, mat.cols, mat.rows, channels * 8, pitch, 0xFF0000, 0xFF00, 0xFF, 0xFF000000);
	} else {
		surface_ = SDL_CreateRGBSurfaceFrom(mat.data, mat.cols, mat.rows, channels * 8, pitch, 
#if SDL_BYTEORDER == SDL_BIG_ENDIAN
			0xFF0000, 0xFF00, 0xFF,
#else
			0xFF, 0xFF00, 0xFF0000,
#endif
			0x0000000);
	}

	mat_ = new cv::Mat;
	*mat_ = mat;

	// {dbg-lru}
	SDL_SetSurfaceRLE(surface_, 0);
}

surface::~surface()
{
	free_sdl_surface();
}

void surface::free_sdl_surface()
{
	if (surface_ != nullptr) {
		if (!mat_ || surface_->refcount > 1) {
			if (mat_ != nullptr) {
				int ii = 0;
			}
			SDL_FreeSurface(surface_);
		} else {
			VALIDATE(surface_->refcount == 1, null_str);
			surface_->flags |= SDL_PREALLOC;
			SDL_FreeSurface(surface_);
			delete mat_;
			mat_ = nullptr;
		}
		surface_ = nullptr;
	} else {
		VALIDATE(!mat_, null_str);
	}
}

void surface::assign2(SDL_Surface* surf, cv::Mat* mat) 
{
	free_sdl_surface();
	surface_ = surf;
	mat_ = mat;
}
/*
void render_points(SDL_Renderer* renderer, Uint32 argb, const SDL_Point* points, int count)
{
    SDL_Color color = uint32_to_color(argb);
	trender_draw_color_lock lock(renderer, color.r, color.g, color.b, color.a);
    SDL_RenderDrawPoints(renderer, points, count);
}

void render_line(SDL_Renderer* renderer, Uint32 argb, int x1, int y1, int x2, int y2)
{
	SDL_Color color = uint32_to_color(argb);
	trender_draw_color_lock lock(renderer, color.r, color.g, color.b, color.a);
	SDL_RenderDrawLine(renderer, x1, y1, x2, y2);
}

void render_rect_frame(SDL_Renderer* renderer, const SDL_Rect& rect, Uint32 argb, int thickness)
{
	if (rect.w <= 0 || rect.h <= 0) {
		return;
	}
	VALIDATE(thickness > 0 && rect.w > 0 && rect.h > 0, null_str);
	SDL_Color color = uint32_to_color(argb);
	trender_draw_color_lock lock(renderer, color.r, color.g, color.b, color.a);
	if (thickness == 1) {
		SDL_RenderDrawRect(renderer, &rect);
	} else {
		// top
		SDL_Rect rects[4];
		rects[0] = create_rect(rect.x, rect.y, rect.w, thickness);

		// bottom
		rects[1] = create_rect(rect.x, rect.y + rect.h - thickness, rect.w, thickness);

		// left
		rects[2] = create_rect(rect.x, rect.y + thickness, thickness, rect.h - 2 * thickness);

		// right
		rects[3] = create_rect(rect.x + rect.w - thickness, rect.y + thickness, thickness, rect.h - 2 * thickness);

		SDL_RenderFillRects(renderer, rects, 4);
	}
}

void render_rect(SDL_Renderer* renderer, const SDL_Rect& rect, Uint32 argb)
{
	SDL_Color color = uint32_to_color(argb);
	trender_draw_color_lock lock(renderer, color.r, color.g, color.b, color.a);
	SDL_RenderFillRect(renderer, &rect);
}

void render_rects(SDL_Renderer* renderer, Uint32 argb, const SDL_Rect* rects, int count)
{
	SDL_Color color = uint32_to_color(argb);
	trender_draw_color_lock lock(renderer, color.r, color.g, color.b, color.a);
	SDL_RenderFillRects(renderer, rects, count);
}
*/
// Check that the surface is neutral bpp 32, possibly with an empty alpha channel.
bool is_neutral_surface(const surface& surf)
{
	const SDL_PixelFormat* format = surf->format;
	// don't only use (format->BitsPerPixel != 32), it will result access invalidate in uncopy_32(SDL)!
	return SDL_BITSPERPIXEL(format->format) == 32 && (format->BytesPerPixel == 4 && format->Rmask == 0xFF0000u && (format->Amask | 0xFF000000u) == 0xFF000000u);
}

surface_lock::surface_lock(surface &surf) : surface_(surf), locked_(false)
{
	if (SDL_MUSTLOCK(surface_)) {
		locked_ = SDL_LockSurface(surface_) == 0;
	}
}

surface_lock::~surface_lock()
{
	if (locked_) {
		SDL_UnlockSurface(surface_);
	}
}

const_surface_lock::const_surface_lock(const surface &surf) : surface_(surf), locked_(false)
{
	if (SDL_MUSTLOCK(surface_)) {
		locked_ = SDL_LockSurface(surface_) == 0;
	}
}

const_surface_lock::~const_surface_lock()
{
	if (locked_) {
		SDL_UnlockSurface(surface_);
	}
}

tsurface_2_mat_lock::tsurface_2_mat_lock(const surface& surf) 
	: mat()
	, surface_(surf)
	, locked_(false)
{
	VALIDATE(surf, null_str);

	const int BytesPerPixel = surf->format->BytesPerPixel;
	VALIDATE(BytesPerPixel == 3 || BytesPerPixel == 4, null_str);

	if (SDL_MUSTLOCK(surface_)) {
		VALIDATE(BytesPerPixel == 4, null_str);
		locked_ = SDL_LockSurface(surface_) == 0;
	}
	mat = cv::Mat(surf->h, surf->w, surf->format->BytesPerPixel == 4? CV_8UC4: CV_8UC3, surf->pixels);
}

tsurface_2_mat_lock::~tsurface_2_mat_lock()
{
	if (locked_) {
		SDL_UnlockSurface(surface_);
	}
}

ttexture_2_mat_lock::ttexture_2_mat_lock(texture& tex) 
	: mat()
	, texture_(tex)
{
	uint32_t format;
	int access, width, height;
	SDL_QueryTexture(tex.get(), &format, &access, &width, &height);
	VALIDATE(access == SDL_TEXTUREACCESS_STREAMING, null_str);

	uint8_t* pixels = nullptr;
	int pitch = 0;
	SDL_LockTexture(tex.get(), NULL, (void**)&pixels, &pitch);
	VALIDATE(pitch == width * 4, null_str);
	mat = cv::Mat(height, width, CV_8UC4, pixels);
}

struct RGB2Gray
{
	enum {
		yuv_shift = 14,
		xyz_shift = 12,
		R2Y = 4899, // == R2YF*16384
		G2Y = 9617, // == G2YF*16384
		B2Y = 1868, // == B2YF*16384
		BLOCK_SIZE = 256
	};

    RGB2Gray(int _srccn, int blueIdx, const int* coeffs) : srccn(_srccn)
    {
        const int coeffs0[] = { R2Y, G2Y, B2Y };
        if(!coeffs) coeffs = coeffs0;

        int b = 0, g = 0, r = (1 << (yuv_shift-1));
        int db = coeffs[blueIdx^2], dg = coeffs[1], dr = coeffs[blueIdx];

		if (tab[0] == 0 && tab[256] == 0 && tab[512] == r && tab[1] == db && tab[257] == dg && tab[513] == r + dr) {
			return;
		}
        for( int i = 0; i < 256; i++, b += db, g += dg, r += dr )
        {
            tab[i] = b;
            tab[i+256] = g;
            tab[i+512] = r;
        }
    }
    void translate(const uchar* src, uchar* dst, int n) const
    {
        int scn = srccn;
        const int* _tab = tab;
        for(int i = 0; i < n; i++, src += scn)
            dst[i] = (uchar)((_tab[src[0]] + _tab[src[1]+256] + _tab[src[2]+512]) >> yuv_shift);
    }
    int srccn;
	int tab[256*3];
};

struct Gray2RGB
{
    Gray2RGB(int _dstcn) : dstcn(_dstcn) {}
    void translate(const uchar* src, uchar* dst, int n) const
    {
        if( dstcn == 3 )
            for( int i = 0; i < n; i++, dst += 3 )
            {
                dst[0] = dst[1] = dst[2] = src[i];
            }
        else
        {
            for( int i = 0; i < n; i++, dst += 4 )
            {
                dst[0] = dst[1] = dst[2] = src[i];
                dst[3] = 255;
            }
        }
    }

    int dstcn;
};

tframe_ticks frame_ticks = {0, 0, 0, 0, 0};

void cvtColor2(const cv::Mat& _src, cv::Mat& _dst, int code)
{
	VALIDATE(code == cv::COLOR_BGRA2GRAY || code == cv::COLOR_GRAY2BGRA, null_str);

	const uint32_t start = SDL_GetTicks();
	if (code == cv::COLOR_BGRA2GRAY) {
		VALIDATE(_src.type() == CV_8UC4, null_str);

		_dst.create(_src.size(), CV_8UC1);
		RGB2Gray translate(4, 0, nullptr);
		translate.translate(_src.data, _dst.data, _dst.rows * _dst.cols);

	} else if (code == cv::COLOR_GRAY2BGRA) {
		VALIDATE(_src.type() == CV_8UC1, null_str);

		_dst.create(_src.size(), CV_8UC4);
		Gray2RGB translate(4);
		translate.translate(_src.data, _dst.data, _src.rows * _src.cols);

	}

	const uint32_t mid = SDL_GetTicks();
	cv::cvtColor(_src, _dst, code);

	uint32_t end = SDL_GetTicks();

	frame_ticks.frames ++;
	frame_ticks.task1 += mid - start;
	frame_ticks.task2 += end - mid;

	if (!(frame_ticks.frames % 100)) {
		SDL_Log("frames(%i), rose(%7.2f), cv(%7.2f)\n", frame_ticks.frames, 
			1.0 * frame_ticks.task1 / frame_ticks.frames,
			1.0 * frame_ticks.task2 / frame_ticks.frames);
	}
}

uint32_t decode_color(const std::string& color)
{
	if (color.empty()) {
		return 0;
	}

	if (color.find(',') == std::string::npos) {
		const char* c_str = color.c_str();	
		if (c_str[0] == '(') {
			return FORMULA_COLOR;
		} else if (c_str[0] >= '0' && c_str[0] <= '9') {
			return PREDEFINE_COLOR + atoi(c_str);
		}
		VALIDATE(false, null_str);
	}

	std::vector<std::string> fields = utils::split(color);
	// make sure we have four fields
	while (fields.size() < 4) fields.push_back("0");

	uint32_t result = 0;
	for (int i = 0; i < 4; ++i) {
		// shift the previous value before adding, since it's a nop on the
		// first run there's no need for an if.
		result = result << 8;
		// result |= lexical_cast_default<int>(fields[i]);
		result |= utils::to_int(fields[i]);
	}
	if (!(result & 0xff000000)) {
		// avoid to confuse with special color.
		result = 0;
	}
	return result;
}

std::string encode_uint32_color(const uint32_t argb)
{
	return encode_SDL_color(uint32_to_color(argb));
}

std::string encode_SDL_color(const SDL_Color& argb)
{
	char buf[64];
	int msg_len = SDL_snprintf(buf, sizeof(buf), "%i, %i, %i, %i",
		int(argb.a), int(argb.r), int(argb.g), int(argb.b));
	return buf;
}

SDL_Color uint32_to_color(const uint32_t argb)
{
	SDL_Color result;
	result.r = (0x00FF0000 & argb) >> 16;
	result.g = (0x0000FF00 & argb) >> 8;
	result.b = (0x000000FF & argb);
	result.a = (0xFF000000 & argb) >> 24;
	return result;
}

uint32_t color_to_uint32(const SDL_Color& color)
{
	return color.a << 24 | color.r << 16 | color.g << 8 | color.b;
}

SDL_Color create_color(const unsigned char red
		, unsigned char green
		, unsigned char blue
		, unsigned char alpha)
{
	SDL_Color result;
	result.r = red;
	result.g = green;
	result.b = blue;
	result.a = alpha;

	return result;
}

void put_pixel(
		  const ptrdiff_t start
		, const Uint32 color
		, const unsigned w
		, const unsigned x
		, const unsigned y)
{
	*reinterpret_cast<Uint32*>(start + (y * w * 4) + x * 4) = color;
}

// only condition: x1 >= x2.
void draw_line(
		  surface& canvas
		, Uint32 color
		, int x1
		, int y1
		, int x2
		, int y2)
{
	ptrdiff_t start = reinterpret_cast<ptrdiff_t>(canvas->pixels);
	int w = canvas->w;
	int h = canvas->h;

	// SDL_Log("{draw_line}(%ix%i), (x1: %i, x2: %i), (y1: %i, y2: %i)", w, h, x1, x2, y1, y2);
	VALIDATE(x2 >= x1, null_str);
	if (x1 >= w) {
		return;
	}
	if (x2 >= w) {
		x2 = w - 1;
	}

	// use a special case for vertical lines
	if (x1 == x2) {
		if (x1 < 0) {
			return;
		}
		if (y2 < y1) {
			std::swap(y1, y2);
		}

		if (y1 >= h) {
			return;
		}
		if (y2 >= h) {
			y2 = h - 1;
		}
		for (int y = y1; y <= y2; ++ y) {
			put_pixel(start, color, w, x1, y);
		}
		return;
	}

	// use a special case for horizontal lines
	if (y1 == y2) {
		if (y1 < 0 || y1 >= h) {
			return;
		}
		for (int x = x1; x <= x2; ++ x) {
			put_pixel(start, color, w, x, y1);
		}
		return;
	}

	// Algorithm based on
	// http://de.wikipedia.org/wiki/Bresenham-Algorithmus#Kompakte_Variante
	// version of 26.12.2010.
	const int dx = x2 - x1; // precondition x2 >= x1
	const int dy = abs(y2 - y1);
	const int step_x = 1;
	const int step_y = y1 < y2 ? 1 : -1;
	int err = (dx > dy ? dx : -dy) / 2;
	int e2;

	for (;;) {
		if (x1 > 0 && x1 < w && y1 > 0 && y1 < h) {
			put_pixel(start, color, w, x1, y1);
		}
		if (x1 == x2 && y1 == y2) {
			break;
		}
		e2 = err;
		if (e2 > -dx) {
			err -= dy;
			x1 += step_x;
		}
		if (e2 <  dy) {
			err += dx;
			y1 += step_y;
		}
	}
}

void draw_circle(
		  surface& canvas
		, Uint32 color
		, const unsigned x_center
		, const unsigned y_center
		, const unsigned radius
		, bool require_map)
{
	if (require_map) {
		color = SDL_MapRGBA(canvas->format,
			((color & 0xFF000000) >> 24),
			((color & 0x00FF0000) >> 16),
			((color & 0x0000FF00) >> 8),
			((color & 0x000000FF)));
	}

	ptrdiff_t start = reinterpret_cast<ptrdiff_t>(canvas->pixels);
	unsigned w = canvas->w;

	VALIDATE(static_cast<int>(x_center + radius) < canvas->w, null_str);
	VALIDATE(static_cast<int>(x_center - radius) >= 0, null_str);
	VALIDATE(static_cast<int>(y_center + radius) < canvas->h, null_str);
	VALIDATE(static_cast<int>(y_center - radius) >= 0, null_str);

	// Algorithm based on
	// http://de.wikipedia.org/wiki/Rasterung_von_Kreisen#Methode_von_Horn
	// version of 2011.02.07.
	int d = -static_cast<int>(radius);
	int x = radius;
	int y = 0;
	while (!(y > x)) {
		put_pixel(start, color, w, x_center + x, y_center + y);
		put_pixel(start, color, w, x_center + x, y_center - y);
		put_pixel(start, color, w, x_center - x, y_center + y);
		put_pixel(start, color, w, x_center - x, y_center - y);

		put_pixel(start, color, w, x_center + y, y_center + x);
		put_pixel(start, color, w, x_center + y, y_center - x);
		put_pixel(start, color, w, x_center - y, y_center + x);
		put_pixel(start, color, w, x_center - y, y_center - x);

		d += 2 * y + 1;
		++ y;
		if(d > 0) {
			d += -2 * x + 2;
			--x;
		}
	}
}

SDL_Keycode sdl_keysym_from_name(std::string const &keyname)
{
	static bool initialized = false;
	typedef std::map<std::string const, SDL_Keycode> keysym_map_t;
	static keysym_map_t keysym_map;

	if (!initialized) {
		// for (SDL_Keycode i = SDLK_FIRST; i < SDLK_LAST; i = SDL_Keycode(int(i) + 1)) {
		for (SDL_Keycode i = 0; i < 256; i = SDL_Keycode(int(i) + 1)) {
			std::string name = SDL_GetKeyName(i);
			if (!name.empty())
				keysym_map[name] = i;
		}
		initialized = true;
	}

	keysym_map_t::const_iterator it = keysym_map.find(keyname);
	if (it != keysym_map.end())
		return it->second;
	else
		return SDLK_UNKNOWN;
}

bool point_in_rect(int x, int y, const SDL_Rect& rect)
{
	return x >= rect.x && y >= rect.y && x < rect.x + rect.w && y < rect.y + rect.h;
}

bool rects_overlap(const SDL_Rect& rect1, const SDL_Rect& rect2)
{
	return (rect1.x < rect2.x + rect2.w && rect2.x < rect1.x + rect1.w &&
			rect1.y < rect2.y + rect2.h && rect2.y < rect1.y + rect1.h);
}

SDL_Rect intersect_rects(SDL_Rect const &rect1, SDL_Rect const &rect2)
{
	SDL_Rect res;
	res.x = std::max<int>(rect1.x, rect2.x);
	res.y = std::max<int>(rect1.y, rect2.y);
	int w = std::min<int>(rect1.x + rect1.w, rect2.x + rect2.w) - res.x;
	int h = std::min<int>(rect1.y + rect1.h, rect2.y + rect2.h) - res.y;
	if (w <= 0 || h <= 0) return empty_rect;
	res.w = w;
	res.h = h;
	return res;
}

SDL_Rect union_rects(SDL_Rect const &rect1, SDL_Rect const &rect2)
{
	if (rect1.w == 0 || rect1.h == 0) return rect2;
	if (rect2.w == 0 || rect2.h == 0) return rect1;
	SDL_Rect res;
	res.x = std::min<int>(rect1.x, rect2.x);
	res.y = std::min<int>(rect1.y, rect2.y);
	res.w = std::max<int>(rect1.x + rect1.w, rect2.x + rect2.w) - res.x;
	res.h = std::max<int>(rect1.y + rect1.h, rect2.y + rect2.h) - res.y;
	return res;
}

SDL_Rect create_rect(const int x, const int y, const int w, const int h)
{
	SDL_Rect rect;
	rect.x = x;
	rect.y = y;
	rect.w = w;
	rect.h = h;
	return rect;
}

SDL_Point create_point(const int x, const int y)
{
	SDL_Point pt;
	pt.x = x;
	pt.y = y;
	return pt;
}

bool operator<(const surface& a, const surface& b)
{
	return a.get() < b.get();
}

const SDL_PixelFormat& get_neutral_pixel_format()
{
	static bool first_time = true;
	static SDL_PixelFormat format;

	if (first_time) {
		first_time = false;
		// SDL_PIXELFORMAT_ARGB8888
		surface surf(SDL_CreateRGBSurface(SDL_SWSURFACE, 1, 1, 32, 0xFF0000, 0xFF00, 0xFF, 0xFF000000));
		format = *surf->format;
		format.palette = NULL;
	}

	return format;
}

surface clone_surface(const surface &surf)
{
	if (surf == NULL) {
		return NULL;
	}

	// it will create new surface, don't modify surf.
	surface const result = SDL_ConvertSurface(surf, &get_neutral_pixel_format(), SDL_SWSURFACE);
	if (result.get() == nullptr) {
		std::stringstream err;
		err << " size: " << surf->w << "x" << surf->h;
		VALIDATE(result, err.str());
	}
	SDL_SetSurfaceBlendMode(result, SDL_BLENDMODE_BLEND);

	return result;
}

surface create_neutral_surface(int w, int h, bool use_rle)
{
	if (w <= 0 || h <= 0) {
		// error : neutral surface with negative dimensions
		return NULL;
	}

	const SDL_PixelFormat format = get_neutral_pixel_format();
	SDL_Surface* result = SDL_CreateRGBSurface(SDL_SWSURFACE, w, h,
			format.BitsPerPixel,
			format.Rmask,
			format.Gmask,
			format.Bmask,
			format.Amask);

	VALIDATE(result != nullptr, null_str);

	SDL_BlendMode mode;
	SDL_GetSurfaceBlendMode(result, &mode);
	VALIDATE(mode == SDL_BLENDMODE_BLEND, null_str);
	if (!use_rle) {
		SDL_SetSurfaceRLE(result, 0);
	}

	return result;
}

surface makesure_neutral_surface(const surface &surf)
{
	if (surf == NULL) {
		return NULL;
	}

	surface result;
	const SDL_PixelFormat* format = surf->format;
	if (!is_neutral_surface(surf)) {
		// VALIDATE(false, null_str); // I hope app make sure this.
		result = clone_surface(surf);
		VALIDATE(result, null_str);
	} else {
		result = surf;
	}

    SDL_SetSurfaceBlendMode(result, SDL_BLENDMODE_BLEND);
	return result;
}

void fill_surface(surface& surf, uint32_t color)
{
	VALIDATE(surf && is_neutral_surface(surf), null_str);

	{
		surface_lock lock(surf);

		Uint32* beg = lock.pixels();
		Uint32* end = beg + surf->w * surf->h;

		while (beg != end) {
			*beg = color;
			++beg;
		}
	}
}

SDL_Rect calculate_max_foreground_region(const surface& surf, uint32_t background)
{
	VALIDATE(surf.get(), null_str);
	SDL_Rect ret{ INT_MAX, INT_MAX, -1, -1};

	const_surface_lock lock(surf);

	int w = surf->w;
	int h = surf->h;

	for (int row = 0; row < h; row ++) {
		const uint32_t* data = lock.pixels() + row * w;
		for (int col = 0; col < w; col ++) {
			uint32_t value = data[col];
			if (value != background) {
				if (col < ret.x) {
					ret.x = col;
				}
				if (col > ret.w) {
					ret.w = col;
				}
				if (row < ret.y) {
					ret.y = row;
				}
				if (row > ret.h) {
					ret.h = row;
				}
			}
		}
	}

	if (ret.w != -1) {
		VALIDATE(ret.h != -1, null_str);
		ret.w = ret.w - ret.x + 1;
		ret.h = ret.h - ret.y + 1;
	}
	return ret;
}

surface stretch_surface_horizontal(const surface& surf, const unsigned w, int pixels)
{
	if (surf == NULL)
		return NULL;

	if (static_cast<int>(w) == surf->w) {
		return surf;
	}
	VALIDATE(w > 0 && is_neutral_surface(surf), null_str);

	surface dst(create_neutral_surface(w, surf->h));
	if (dst == NULL) {
		std::cerr << "Could not create surface to scale onto\n";
		return NULL;
	}

	{
		// Extra scoping used for the surface_lock.
		const_surface_lock src_lock(surf);
		surface_lock dst_lock(dst);

		const Uint32* const src_pixels = src_lock.pixels();
		Uint32* dst_pixels = dst_lock.pixels();

		for(unsigned y = 0; y < static_cast<unsigned>(surf->h); ++y) {
			const Uint32 pixel = src_pixels [y * surf->w];
			for(unsigned x = 0; x < w; ++x) {

				*dst_pixels++ = pixel;

			}
		}
	}

	return dst;
}

surface stretch_surface_vertical(const surface& surf, const unsigned h, int pixels)
{
	if (surf == NULL)
		return NULL;

	if (static_cast<int>(h) == surf->h) {
		return surf;
	}
	VALIDATE(h > 0 && is_neutral_surface(surf), null_str);

	surface dst(create_neutral_surface(surf->w, h));
	if (dst == NULL) {
		std::cerr << "Could not create surface to scale onto\n";
		return NULL;
	}

	{
		// Extra scoping used for the surface_lock.
		const_surface_lock src_lock(surf);
		surface_lock dst_lock(dst);

		const Uint32* const src_pixels = src_lock.pixels();
		Uint32* dst_pixels = dst_lock.pixels();

		for(unsigned y = 0; y < static_cast<unsigned>(h); ++y) {
		  for(unsigned x = 0; x < static_cast<unsigned>(surf->w); ++x) {

				*dst_pixels++ = src_pixels[x];
			}
		}
	}

	return dst;
}

// Find the maximum size that satisfies the aspect ratio of @(ratio_w, ratio_h)
// and without exceeding @(bound_w, bound_h).
SDL_Size calculate_max_size_with_ratio(const int ratio_w, const int ratio_h, const int content_w, const int content_h)
{
    if (ratio_w <= 0 || ratio_h <= 0 || content_w <= 0 || content_h <= 0) {
        return {0, 0};
    }
    
    double ratio = ratio_w * 1.0 / ratio_h;
    
    int w = content_w;
    int h = static_cast<int>(content_w / ratio);
    
    if (h > content_h) {
        h = content_h;
        w = static_cast<int>(content_h * ratio);
    }
    
    // Floating-point calculation may overflow.
    if (w > content_w) {
        w = content_w;
    }
    if (h > content_h) {
        h = content_h;
    }
    
    return {w, h};
}

tpoint calculate_adaption_ratio_size(const int restrict_w, const int restrict_h, const int content_w, const int content_h)
{
	if (restrict_w <= 0 || restrict_h <= 0 || content_w <= 0 || content_h <= 0) {
		SDL_Log("calculate_adaption_ratio_size(%i, %i, %i, %i), invalid parameter", restrict_w, restrict_h, content_w, content_h);
		VALIDATE(false, null_str);
	}

	double wratio = restrict_w * 1.0 / content_w;
	double hratio = restrict_h * 1.0 / content_h;
	double ratio = wratio> hratio? hratio: wratio;

	tpoint result(static_cast<int>(content_w * ratio), static_cast<int>(content_h * ratio));
	if (result.x > restrict_w) {
		result.x = restrict_w;
	}
	if (result.y > restrict_h) {
		result.y = restrict_h;
	}
	return result;
}

surface get_adaption_ratio_surface(const surface& src, const int restrict_width, const int restrict_height)
{
	if (src->w == restrict_width && src->h == restrict_height) {
		return src;
	}

	tpoint center = calculate_adaption_ratio_size(restrict_width, restrict_height, src->w, src->h);
	surface center_surf = src;
	if (src->w != center.x || src->h != center.y) {
		center_surf = scale_surface(src, center.x, center.y);
	}
	surface result = create_neutral_surface(restrict_width, restrict_height);
	fill_surface(result, 0xffffffff);
	SDL_Rect dst_rect{(restrict_width - center.x) / 2, (restrict_height - center.y) / 2, center_surf->w, center_surf->h};
	sdl_blit(center_surf, nullptr, result, &dst_rect);
	return result;
}

cv::Mat get_adaption_ratio_mat(const cv::Mat& src, const int restrict_width, const int restrict_height)
{
	VALIDATE(src.channels() == 1 && restrict_width > 0 && restrict_height > 0, null_str);
	if (src.cols == restrict_width && src.rows == restrict_height) {
		return src;
	}

	tpoint center = calculate_adaption_ratio_size(restrict_width, restrict_height, src.cols, src.rows);
	cv::Mat center_mat = src;
	if (src.cols != center.x || src.rows != center.y) {
		cv::resize(src, center_mat, cv::Size(center.x, center.y));
	}
	cv::Mat result(restrict_height, restrict_width, CV_8UC1, cv::Scalar(255));

	cv::Rect roi((restrict_width - center.x) / 2, (restrict_height - center.y) / 2, center.x, center.y);
	center_mat.copyTo(result(roi));

	return result;
}

tpoint calculate_adaption_ratio_size_cut(const int outer_w, const int outer_h, const int inner_w, const int inner_h)
{
	if (outer_w <= 0 || outer_h <= 0 || inner_w <= 0 || inner_h <= 0) {
		std::stringstream err;
		err << "calculate_adaption_ratio_size_cut(" << outer_w << "," << outer_h << "," << inner_w << "," << inner_h << "), invalid parameter";
		VALIDATE(false, err.str());
	}

	double wratio = outer_w * 1.0 / inner_w;
	double hratio = outer_h * 1.0 / inner_h;
	double ratio = wratio > hratio? wratio: hratio;

	tpoint result(static_cast<int>(outer_w / ratio), static_cast<int>(outer_h / ratio));
	if (result.x > inner_w) {
		result.x = inner_w;
	}
	if (result.y > inner_h) {
		result.y = inner_h;
	}
	return result;
}

void erase_isolated_pixel(cv::Mat& src, const int font_gray, const int background_gray)
{
	VALIDATE(src.channels() == 1, null_str);
	std::unique_ptr<uint8_t[]> gray_array(new uint8_t[src.rows * src.cols]);
	uint8_t* gray_array_ptr = gray_array.get();

	for (int row = 0; row < src.rows; row ++) {
		const uint8_t* data = src.ptr<uint8_t>(row);
		memcpy(gray_array_ptr + src.cols * row, data, src.cols); 
	}
	// check pixel, if isolated, erase it.
	for (int row = 0; row < src.rows; row ++) {
		const int line_pixel_index = row * src.cols;
		for (int col = 0; col < src.cols; col ++) {
			const int current_index = line_pixel_index + col;
			int gray = gray_array_ptr[current_index];
			if (gray == font_gray) {
				bool twice = false;
				// above line
				if (row > 0) {
					if (col > 0) {
						if (gray_array_ptr[current_index - src.cols - 1] == font_gray) {
							continue;
						}
					}
					if (gray_array_ptr[current_index - src.cols] == font_gray) {
						continue;
					}
					if (col < src.cols - 1) {
						if (gray_array_ptr[current_index - src.cols + 1] == font_gray) {
							continue;
						}
					}
				}
				// this line
				if (col > 0) {
					if (gray_array_ptr[current_index - 1] == font_gray) {
						continue;
					}
				}
				if (col < src.cols - 1) {
					if (gray_array_ptr[current_index + 1] == font_gray) {
						continue;
					}
				}

				// below 1# line
				if (row < src.rows - 1) {
					if (col > 0) {
						if (gray_array_ptr[current_index + src.cols - 1] == font_gray) {
							continue;
						}
					}
					if (col < src.cols - 1) {
						if (gray_array_ptr[current_index + src.cols + 1] == font_gray) {
							continue;
						}
					}
					if (gray_array_ptr[current_index + src.cols] == font_gray) {
						twice = true;
					}
				}
				if (!twice) {
					src.at<uint8_t>(row, col) = background_gray; 
				} else {
					// below 2# line
					if (row < src.rows - 2) {
						if (col > 0) {
							if (gray_array_ptr[current_index + 2 * src.cols - 1] == font_gray) {
								continue;
							}
						}
						if (col < src.cols - 2) {
							if (gray_array_ptr[current_index + 2 * src.cols + 1] == font_gray) {
								continue;
							}
						}
						if (gray_array_ptr[current_index + 2 * src.cols] == font_gray) {
							continue;
						}
					}
					src.at<uint8_t>(row, col) = background_gray; 
					src.at<uint8_t>(row + 1, col) = background_gray; 
				}
			}
		}
	}
}

uint32_t surf_calculate_most_color(const surface& surf)
{
	VALIDATE(surf.get() != nullptr, null_str);
	tsurface_2_mat_lock mat_lock(surf);
	const cv::Mat& src = mat_lock.mat;

	std::map<uint32_t, int> colors;
	uint32_t color;
	std::map<uint32_t, int>::iterator find_it;

	const int channels = src.channels();
	const int ncols = src.cols * channels;
	for (int row = 0; row < src.rows; row ++) {
		const uint32_t* data = src.ptr<uint32_t>(row);
		for (int col = 0; col < src.cols; col ++) {
			color = data[col];
			find_it = colors.find(color);
			if (find_it != colors.end()) {
				find_it->second ++;
			} else {
				colors.insert(std::make_pair(color, 1));
			}
		}
	}
	int result = 0;
	int max_pixels = 0;
	for (std::map<uint32_t, int>::const_iterator it = colors.begin(); it != colors.end(); ++ it) {
		if (it->second > max_pixels) {
			max_pixels = it->second;
			result = it->first;
		}
	}
	return result;
}

double calculate_surface_blur(const surface& surf, const cv::Rect& roi)
{
	VALIDATE(surf.get() != nullptr && roi.width > 0 && roi.height > 0, null_str);
	tsurface_2_mat_lock lock(surf);
	cv::Mat gray;

	cv::cvtColor(lock.mat(roi), gray, cv::COLOR_BGRA2GRAY);

	// use 3x3 Laplacian calulate
	// cv::Laplacian(gray, gray, CV_16S, 3);
	// cv::Laplacian(gray, gray, CV_8U, 3);
	cv::Mat laplacian_gray;
	cv::Laplacian(gray, laplacian_gray, gray.depth());

	double Iave = 0, Idelta = 0;
	for (int row = 0; row < laplacian_gray.rows; row ++) {
		const uint8_t* data = laplacian_gray.ptr<uint8_t>(row);
		for (int col = 0; col < laplacian_gray.cols; col ++) {
			int gray_value = data[col];
			Idelta = Idelta + (gray_value - Iave) * (gray_value - Iave);
		}
	}
	Idelta = Idelta / (laplacian_gray.cols * laplacian_gray.rows);

	return Idelta;
}

// NOTE: Don't pass this function 0 scaling arguments.
surface scale_surface(const surface& surf, int w, int h)
{
	if (surf == NULL) {
		return NULL;
	}

	VALIDATE(w >= 0 && h >= 0, null_str);

	if (w == surf->w && h == surf->h) {
		return surf;
	}

	// ---- soft start -----
	tsurface_2_mat_lock mat_lock(surf);
	cv::Size czSize(w, h);
	cv::Mat dst_mat;
	cv::resize(mat_lock.mat, dst_mat, cv::Size(w, h));

	surface dst(dst_mat);

	// Now both surfaces are always in the "neutral" pixel format
	if (dst == NULL) {
		return NULL;
	}

	return dst;
}

surface scale_surface_blended(const surface &surf, int w, int h, bool optimize)
{
	if (surf== NULL)
		return NULL;

	if (w == surf->w && h == surf->h) {
		return surf;
	}
	VALIDATE(w >= 0 && h >= 0 && is_neutral_surface(surf), null_str);

	surface dst(create_neutral_surface(w,h));
	if (dst == NULL) {
		std::cerr << "Could not create surface to scale onto\n";
		return NULL;
	}

	const double xratio = static_cast<double>(surf->w)/
			              static_cast<double>(w);
	const double yratio = static_cast<double>(surf->h)/
			              static_cast<double>(h);

	{
		const_surface_lock src_lock(surf);
		surface_lock dst_lock(dst);

		const Uint32* const src_pixels = src_lock.pixels();
		Uint32* const dst_pixels = dst_lock.pixels();

		double ysrc = 0.0;
		for(int ydst = 0; ydst != h; ++ydst, ysrc += yratio) {
			double xsrc = 0.0;
			for(int xdst = 0; xdst != w; ++xdst, xsrc += xratio) {
				double red = 0.0, green = 0.0, blue = 0.0, alpha = 0.0;

				double summation = 0.0;

				// We now have a rectangle, (xsrc,ysrc,xratio,yratio)
				// which we want to derive the pixel from
				for(double xloc = xsrc; xloc < xsrc+xratio; xloc += 1.0) {
					const double xsize = std::min<double>(std::floor(xloc+1.0)-xloc,xsrc+xratio-xloc);
					for(double yloc = ysrc; yloc < ysrc+yratio; yloc += 1.0) {
						const int xsrcint = std::max<int>(0,std::min<int>(surf->w-1,static_cast<int>(xsrc)));
						const int ysrcint = std::max<int>(0,std::min<int>(surf->h-1,static_cast<int>(ysrc)));

						const double ysize = std::min<double>(std::floor(yloc+1.0)-yloc,ysrc+yratio-yloc);

						Uint8 r,g,b,a;

						SDL_GetRGBA(src_pixels[ysrcint*surf->w + xsrcint],surf->format,&r,&g,&b,&a);
						const double value = xsize*ysize*double(a)/255.0;
						summation += value;

						red += r*value;
						green += g*value;
						blue += b*value;
						alpha += a*value;
					}
				}

				if(summation == 0.0)
					summation = 1.0;

				red /= summation;
				green /= summation;
				blue /= summation;
				alpha /= summation;

				dst_pixels[ydst*dst->w + xdst] = SDL_MapRGBA(dst->format,Uint8(red),Uint8(green),Uint8(blue),Uint8(alpha));
			}
		}
	}

	return optimize ? makesure_neutral_surface(dst) : dst;
}

// alpha: Original image weight (1.0 for the original image, 0.0 for completely white)
void add_white_overlay_surface(surface& surf, double alpha)
{
	VALIDATE(surf.get() != nullptr, null_str);
	VALIDATE(alpha > -0.00001 && alpha < 1.00001, null_str);

	tsurface_2_mat_lock lock(surf);
	cv::Mat img = lock.mat;

    // 2. Create a pure white mask (BGR: 255, 255, 255) with the same dimensions as the image.
    cv::Mat overlay = cv::Mat::ones(img.size(), img.type()) * 255;

    // 3. Set the blending coefficient.
	// double alpha = 0.5; // Original image weight (1.0 for the original image, 0.0 for completely white)
    double beta  = 1.0 - alpha; // 'white mask' weight
    double gamma = 0.0; // Constant gain, usually set to 0.

    // 4. Perform fusion.: dst = img * alpha + overlay * beta + gamma
    // cv::Mat result;
    // cv::addWeighted(img, alpha, overlay, beta, gamma, result);
	cv::addWeighted(img, alpha, overlay, beta, gamma, img);
}

surface rotate_landscape_anticolockwise90(const surface& surf)
{
	if (surf == NULL) {
		return NULL;
	}

	VALIDATE(surf->w >= surf->h, null_str);

	tsurface_2_mat_lock lock(surf);

	const int max_size = surf->w;
	cv::Size new_size{max_size, max_size};
	cv::Point center(max_size / 2, max_size / 2);
	cv::Mat rotMat = cv::getRotationMatrix2D(center, 90, 1);
	cv::Mat rotated;
	cv::warpAffine(lock.mat, rotated, rotMat, new_size);

	cv::Mat img_crop = rotated(cv::Rect(0, 0, surf->h, surf->w)).clone();

	return img_crop;
}

surface adjust_surface_color(const surface &surf, int red, int green, int blue, bool optimize)
{
	if(surf == NULL)
		return NULL;

	if((red == 0 && green == 0 && blue == 0))
		return optimize ? makesure_neutral_surface(surf) : surf;

	surface nsurf(clone_surface(surf));

	if(nsurf == NULL) {
		std::cerr << "failed to make neutral surface\n";
		return NULL;
	}

	{
		surface_lock lock(nsurf);
		Uint32* beg = lock.pixels();
		Uint32* end = beg + nsurf->w*surf->h;

		while(beg != end) {
			Uint8 alpha = (*beg) >> 24;

			if(alpha) {
				Uint8 r, g, b;
				r = (*beg) >> 16;
				g = (*beg) >> 8;
				b = (*beg) >> 0;

				r = std::max<int>(0,std::min<int>(255,int(r)+red));
				g = std::max<int>(0,std::min<int>(255,int(g)+green));
				b = std::max<int>(0,std::min<int>(255,int(b)+blue));

				*beg = (alpha << 24) + (r << 16) + (g << 8) + b;
			}

			++beg;
		}
	}

	return optimize ? makesure_neutral_surface(nsurf) : nsurf;
}

void adjust_surface_color2(surface &surf, int red, int green, int blue)
{
	if (!surf || (red == 0 && green == 0 && blue == 0)) {
		return;
	}

	{
		surface_lock lock(surf);
		Uint32* beg = lock.pixels();
		Uint32* end = beg + surf->w*surf->h;

		while (beg != end) {
			Uint8 alpha = (*beg) >> 24;

			if (alpha) {
				Uint8 r, g, b;
				r = (*beg) >> 16;
				g = (*beg) >> 8;
				b = (*beg) >> 0;

				r = std::max<int>(0,std::min<int>(255,int(r)+red));
				g = std::max<int>(0,std::min<int>(255,int(g)+green));
				b = std::max<int>(0,std::min<int>(255,int(b)+blue));

				*beg = (alpha << 24) + (r << 16) + (g << 8) + b;
			}

			++ beg;
		}
	}
}

surface greyscale_image(const surface &surf, bool optimize)
{
	if(surf == NULL)
		return NULL;

	surface nsurf(clone_surface(surf));
	if(nsurf == NULL) {
		std::cerr << "failed to make neutral surface\n";
		return NULL;
	}

	{
		surface_lock lock(nsurf);
		Uint32* beg = lock.pixels();
		Uint32* end = beg + nsurf->w*surf->h;

		while(beg != end) {
			Uint8 alpha = (*beg) >> 24;

			if(alpha) {
				Uint8 r, g, b;
				r = (*beg) >> 16;
				g = (*beg) >> 8;
				b = (*beg);
				//const Uint8 avg = (red+green+blue)/3;

				// Use the correct formula for RGB to grayscale conversion.
				// Ok, this is no big deal :)
				// The correct formula being:
				// gray=0.299red+0.587green+0.114blue
				const Uint8 avg = static_cast<Uint8>((
					77  * static_cast<Uint16>(r) +
					150 * static_cast<Uint16>(g) +
					29  * static_cast<Uint16>(b)  ) / 256);

				*beg = (alpha << 24) | (avg << 16) | (avg << 8) | avg;
			}

			++beg;
		}
	}

	return optimize ? makesure_neutral_surface(nsurf) : nsurf;
}

surface shadow_image(const surface &surf, bool optimize)
{
	if(surf == NULL)
		return NULL;

	// we blur it, and reuse the neutral surface created by the blur function (optimized = false)
	surface nsurf (blur_alpha_surface(surf, 2, false));

	if(nsurf == NULL) {
		std::cerr << "failed to blur the shadow surface\n";
		return NULL;
	}

	{
		surface_lock lock(nsurf);
		Uint32* beg = lock.pixels();
		Uint32* end = beg + nsurf->w*surf->h;

		while(beg != end) {
			Uint8 alpha = (*beg) >> 24;

			if(alpha) {
				// increase alpha and color in black (RGB=0)
				// with some stupid optimization for handling maximum values
				if (alpha < 255/4)
					*beg = (alpha*4) << 24;
				else
					*beg = 0xFF000000; // we hit the maximum
			}

			++beg;
		}
	}

	return optimize ? makesure_neutral_surface(nsurf) : nsurf;
}


surface recolor_image(surface surf, const std::map<Uint32, Uint32>& map_rgb, bool optimize){
	if(surf == NULL)
		return NULL;

	if(map_rgb.size()){
	     surface nsurf(clone_surface(surf));
	     if(nsurf == NULL) {
			std::cerr << "failed to make neutral surface\n";
			return NULL;
	     }

		surface_lock lock(nsurf);
		Uint32* beg = lock.pixels();
		Uint32* end = beg + nsurf->w*surf->h;

		std::map<Uint32, Uint32>::const_iterator map_rgb_end = map_rgb.end();

		while(beg != end) {
			Uint8 alpha = (*beg) >> 24;

			if(alpha){	// don't recolor invisible pixels.
				// palette use only RGB channels, so remove alpha
				Uint32 oldrgb = (*beg) & 0x00FFFFFF;
				std::map<Uint32, Uint32>::const_iterator i = map_rgb.find(oldrgb);
				if(i != map_rgb.end()){
					*beg = (alpha << 24) + i->second;
				}
			}
		++beg;
		}

		return optimize ? makesure_neutral_surface(nsurf) : nsurf;
	}
	return surf;
}

surface brighten_image(const surface &surf, fixed_t amount, bool optimize)
{
	if(surf == NULL) {
		return NULL;
	}

	surface nsurf(clone_surface(surf));

	if(nsurf == NULL) {
		std::cerr << "could not make neutral surface...\n";
		return NULL;
	}

	{
		surface_lock lock(nsurf);
		Uint32* beg = lock.pixels();
		Uint32* end = beg + nsurf->w*surf->h;

		if (amount < 0) amount = 0;
		while(beg != end) {
			Uint8 alpha = (*beg) >> 24;

			if(alpha) {
				Uint8 r, g, b;
				r = (*beg) >> 16;
				g = (*beg) >> 8;
				b = (*beg);

				r = (Uint8)std::min<unsigned>(unsigned(fxpmult(r, amount)),255);
				g = (Uint8)std::min<unsigned>(unsigned(fxpmult(g, amount)),255);
				b = (Uint8)std::min<unsigned>(unsigned(fxpmult(b, amount)),255);

				*beg = (alpha << 24) + (r << 16) + (g << 8) + b;
			}

			++beg;
		}
	}

	return optimize ? makesure_neutral_surface(nsurf) : nsurf;
}

surface adjust_surface_alpha(const surface& surf, fixed_t amount)
{
	if (surf== NULL) {
		return NULL;
	}

	surface nsurf(clone_surface(surf));

	if(nsurf == NULL) {
		std::cerr << "could not make neutral surface...\n";
		return NULL;
	}

	{
		surface_lock lock(nsurf);
		Uint32* beg = lock.pixels();
		Uint32* end = beg + nsurf->w*surf->h;

		if (amount < 0) amount = 0;
		while(beg != end) {
			Uint8 alpha = (*beg) >> 24;

			if(alpha) {
				Uint8 r, g, b;
				r = (*beg) >> 16;
				g = (*beg) >> 8;
				b = (*beg);

				alpha = (Uint8)std::min<unsigned>(unsigned(fxpmult(alpha,amount)),255);
				*beg = (alpha << 24) + (r << 16) + (g << 8) + b;
			}

			++beg;
		}
	}

	return nsurf;
}

void adjust_surface_rect_alpha2(surface& surf, fixed_t amount, const SDL_Rect& rect, bool inside)
{
	VALIDATE(surf.get(), null_str);

	{
		surface_lock lock(surf);
		uint32_t* pixel = lock.pixels();
		const int width = surf->w;
		const int height = surf->h;
		bool hit;

		if (amount < 0) {
			amount = 0;
		}
		for (int row = 0; row < height; row ++) {
			for (int col = 0; col < width; col ++, pixel ++) {
				Uint8 alpha = (*pixel) >> 24;
				hit = inside? point_in_rect(col, row, rect): !point_in_rect(col, row, rect);

				if (alpha && hit) {
					Uint8 r, g, b;
					r = (*pixel) >> 16;
					g = (*pixel) >> 8;
					b = (*pixel);

					alpha = (Uint8)std::min<unsigned>(unsigned(fxpmult(alpha, amount)), 255);
					*pixel = (alpha << 24) + (r << 16) + (g << 8) + b;
				}
			}
		}
	}
}

surface adjust_surface_alpha_add(const surface &surf, int amount, bool optimize)
{
	if(surf== NULL) {
		return NULL;
	}

	surface nsurf(clone_surface(surf));

	if(nsurf == NULL) {
		std::cerr << "could not make neutral surface...\n";
		return NULL;
	}

	{
		surface_lock lock(nsurf);
		Uint32* beg = lock.pixels();
		Uint32* end = beg + nsurf->w*surf->h;

		while(beg != end) {
			Uint8 alpha = (*beg) >> 24;

			if(alpha) {
				Uint8 r, g, b;
				r = (*beg) >> 16;
				g = (*beg) >> 8;
				b = (*beg);

				alpha = Uint8(std::max<int>(0,std::min<int>(255,int(alpha) + amount)));
				*beg = (alpha << 24) + (r << 16) + (g << 8) + b;
			}

			++beg;
		}
	}

	return optimize ? makesure_neutral_surface(nsurf) : nsurf;
}

surface mask_surface(const surface &surf, const surface &mask, bool* empty_result)
{
	if(surf == NULL) {
		return NULL;
	}
	if(mask == NULL) {
		return surf;
	}
	VALIDATE(is_neutral_surface(mask), null_str);

	surface nsurf = clone_surface(surf);

	if(nsurf == NULL) {
		std::cerr << "could not make neutral surface...\n";
		return NULL;
	}
	if (nsurf->w !=  mask->w) {
		// we don't support efficiently different width.
		// (different height is not a real problem)
		// This function is used on all hexes and usually only for that
		// so better keep it simple and efficient for the normal case
		std::cerr << "Detected an image with bad dimensions :" << nsurf->w << "x" << nsurf->h << "\n";
		std::cerr << "It will not be masked, please use :"<< mask->w << "x" << mask->h << "\n";
		return nsurf;
	}

	bool empty = true;
	{
		surface_lock lock(nsurf);
		const_surface_lock mlock(mask);

		Uint32* beg = lock.pixels();
		Uint32* end = beg + nsurf->w*surf->h;
		const Uint32* mbeg = mlock.pixels();
		const Uint32* mend = mbeg + mask->w*mask->h;

		while(beg != end && mbeg != mend) {
			Uint8 alpha = (*beg) >> 24;

			if(alpha) {
				Uint8 r, g, b;
				r = (*beg) >> 16;
				g = (*beg) >> 8;
				b = (*beg);

				Uint8 malpha = (*mbeg) >> 24;
				if (alpha > malpha) {
					alpha = malpha;
				}
				if(alpha)
					empty = false;

				*beg = (alpha << 24) + (r << 16) + (g << 8) + b;
			}

			++beg;
			++mbeg;
		}
	}
	if(empty_result)
		*empty_result = empty;

	return nsurf;
}

bool in_mask_surface(const surface &surf, const surface &mask)
{
	if(surf == NULL) {
		return false;
	}
	if(mask == NULL){
		return true;
	}

	if (surf->w != mask->w || surf->h != mask->h ) {
		// not same size, consider it doesn't fit
		return false;
	}
	VALIDATE(is_neutral_surface(mask), null_str);

	surface nsurf = clone_surface(surf);

	if(nsurf == NULL) {
		std::cerr << "could not make neutral surface...\n";
		return false;
	}

	{
		surface_lock lock(nsurf);
		const_surface_lock mlock(mask);

		const Uint32* mbeg = mlock.pixels();
		const Uint32* mend = mbeg + mask->w*mask->h;
		Uint32* beg = lock.pixels();
		// no need for 'end', because both surfaces have same size

		while(mbeg != mend) {
			Uint8 malpha = (*mbeg) >> 24;
			if(malpha == 0) {
				Uint8 alpha = (*beg) >> 24;
				if (alpha)
					return false;
			}
			++mbeg;
			++beg;
		}
	}

	return true;
}

bool has_alpha_le(const surface& surf, uint8_t threshold)
{
	VALIDATE(is_neutral_surface(surf), null_str);

	bool hit = false;
	{
		const_surface_lock mlock(surf);

		const Uint32* mbeg = mlock.pixels();
		const Uint32* mend = mbeg + surf->w * surf->h;

		while (mbeg != mend) {
			Uint8 alpha = (*mbeg) >> 24;

			if (alpha <= threshold) {
				hit = true;
				break;
			}


			++ mbeg;
		}
	}

	return hit;
}

surface submerge_alpha(const surface &surf, int depth, float alpha_base, float alpha_delta,  bool optimize)
{
	if(surf== NULL) {
		return NULL;
	}

	surface nsurf(clone_surface(surf));

	{
		surface_lock lock(nsurf);

		Uint32* beg = lock.pixels();
		Uint32* limit = beg + (nsurf->h-depth) * nsurf->w ;
		Uint32* end = beg + nsurf->w * nsurf->h;
		beg = limit; // directlt jump to the bottom part

		while(beg != end){
			Uint8 alpha = (*beg) >> 24;

			if(alpha) {
				Uint8 r, g, b;
				r = (*beg) >> 16;
				g = (*beg) >> 8;
				b = (*beg);
				int d = (beg-limit)/nsurf->w;  // current depth in pixels
				float a = alpha_base - d * alpha_delta;
				fixed_t amount = ftofxp(a<0?0:a);
				alpha = (Uint8)std::min<unsigned>(unsigned(fxpmult(alpha,amount)),255);
				*beg = (alpha << 24) + (r << 16) + (g << 8) + b;
			}

			++beg;
		}

/*
		for(int y = submerge_height; y < nsurf->h; ++y) {
			Uint32* cur = beg + y * nsurf->w;
			Uint32* row_end = beg + (y+1) * nsurf->w;
			float d = y * 1.0 / depth;
			double a = 0.2;//std::max<double>(0, (1-d)*0.3);
			fixed_t amount = ftofxp(a);
			while(cur != row_end) {
				Uint8 alpha = (*cur) >> 24;

				if(alpha) {
					Uint8 r, g, b;
					r = (*cur) >> 16;
					g = (*cur) >> 8;
					b = (*cur);
					alpha = std::min<unsigned>(unsigned(fxpmult(alpha,amount)),255);
					*cur = (alpha << 24) + (r << 16) + (g << 8) + b;
				}

				++cur;
			}
		}*/

	}

	return optimize ? makesure_neutral_surface(nsurf) : nsurf;

}

surface light_surface(const surface &surf, const surface &lightmap, bool optimize)
{
	if(surf == NULL) {
		return NULL;
	}
	if(lightmap == NULL) {
		return surf;
	}
	VALIDATE(is_neutral_surface(lightmap), null_str);

	surface nsurf = clone_surface(surf);

	if(nsurf == NULL) {
		std::cerr << "could not make neutral surface...\n";
		return NULL;
	}
	if (nsurf->w != lightmap->w) {
		// we don't support efficiently different width.
		// (different height is not a real problem)
		// This function is used on all hexes and usually only for that
		// so better keep it simple and efficient for the normal case
		std::cerr << "Detected an image with bad dimensions :" << nsurf->w << "x" << nsurf->h << "\n";
		std::cerr << "It will not be lighted, please use :"<< lightmap->w << "x" << lightmap->h << "\n";
		return nsurf;
	}
	{
		surface_lock lock(nsurf);
		const_surface_lock llock(lightmap);

		Uint32* beg = lock.pixels();
		Uint32* end = beg + nsurf->w * nsurf->h;
		const Uint32* lbeg = llock.pixels();
		const Uint32* lend = lbeg + lightmap->w * lightmap->h;

		while(beg != end && lbeg != lend) {
			Uint8 alpha = (*beg) >> 24;
 			if(alpha) {
				Uint8 lr, lg, lb;

				lr = (*lbeg) >> 16;
				lg = (*lbeg) >> 8;
				lb = (*lbeg);

				Uint8 r, g, b;
				r = (*beg) >> 16;
				g = (*beg) >> 8;
				b = (*beg);

				r = std::max<int>(0,std::min<int>(255,int(r) + lr - 128));
				g = std::max<int>(0,std::min<int>(255,int(g) + lg - 128));
				b = std::max<int>(0,std::min<int>(255,int(b) + lb - 128));

				*beg = (alpha << 24) + (r << 16) + (g << 8) + b;
			}
			++beg;
			++lbeg;
		}
	}

	return optimize ? makesure_neutral_surface(nsurf) : nsurf;
}


surface blur_surface(const surface &surf, int depth, bool optimize)
{
	if(surf == NULL) {
		return NULL;
	}

	surface res = clone_surface(surf);

	if(res == NULL) {
		std::cerr << "could not make neutral surface...\n";
		return NULL;
	}

	SDL_Rect rect = create_rect(0, 0, surf->w, surf->h);
	blur_surface(res, rect, depth);

	return optimize ? makesure_neutral_surface(res) : res;
}

void blur_surface(surface& surf, SDL_Rect rect, int depth)
{
	if(surf == NULL) {
		return;
	}

	const unsigned max_blur = 256;
	if(depth > max_blur) {
		depth = max_blur;
	}

	Uint32 queue[max_blur];
	const Uint32* end_queue = queue + max_blur;

	const Uint32 ff = 0xff;

	const unsigned pixel_offset = rect.y * surf->w + rect.x;

	surface_lock lock(surf);
	for(int y = 0; y < rect.h; ++y) {
		const Uint32* front = &queue[0];
		Uint32* back = &queue[0];
		Uint32 red = 0, green = 0, blue = 0, avg = 0;
		Uint32* p = lock.pixels() + pixel_offset + y * surf->w;
		for(int x = 0; x <= depth && x < rect.w; ++x, ++p) {
			red += ((*p) >> 16)&0xFF;
			green += ((*p) >> 8)&0xFF;
			blue += (*p)&0xFF;
			++avg;
			*back++ = *p;
			if(back == end_queue) {
				back = &queue[0];
			}
		}

		p = lock.pixels() + pixel_offset + y * surf->w;
		for(int x = 0; x < rect.w; ++x, ++p) {
			*p = 0xFF000000
					| (std::min(red/avg,ff) << 16)
					| (std::min(green/avg,ff) << 8)
					| std::min(blue/avg,ff);

			if(x >= depth) {
				red -= ((*front) >> 16)&0xFF;
				green -= ((*front) >> 8)&0xFF;
				blue -= *front&0xFF;
				--avg;
				++front;
				if(front == end_queue) {
					front = &queue[0];
				}
			}

			if(x + depth+1 < rect.w) {
				Uint32* q = p + depth+1;
				red += ((*q) >> 16)&0xFF;
				green += ((*q) >> 8)&0xFF;
				blue += (*q)&0xFF;
				++avg;
				*back++ = *q;
				if(back == end_queue) {
					back = &queue[0];
				}
			}
		}
	}

	for(int x = 0; x < rect.w; ++x) {
		const Uint32* front = &queue[0];
		Uint32* back = &queue[0];
		Uint32 red = 0, green = 0, blue = 0, avg = 0;
		Uint32* p = lock.pixels() + pixel_offset + x;
		for(int y = 0; y <= depth && y < rect.h; ++y, p += surf->w) {
			red += ((*p) >> 16)&0xFF;
			green += ((*p) >> 8)&0xFF;
			blue += *p&0xFF;
			++avg;
			*back++ = *p;
			if(back == end_queue) {
				back = &queue[0];
			}
		}

		p = lock.pixels() + pixel_offset + x;
		for(int y = 0; y < rect.h; ++y, p += surf->w) {
			*p = 0xFF000000
					| (std::min(red/avg,ff) << 16)
					| (std::min(green/avg,ff) << 8)
					| std::min(blue/avg,ff);

			if(y >= depth) {
				red -= ((*front) >> 16)&0xFF;
				green -= ((*front) >> 8)&0xFF;
				blue -= *front&0xFF;
				--avg;
				++front;
				if(front == end_queue) {
					front = &queue[0];
				}
			}

			if(y + depth+1 < rect.h) {
				Uint32* q = p + (depth+1)*surf->w;
				red += ((*q) >> 16)&0xFF;
				green += ((*q) >> 8)&0xFF;
				blue += (*q)&0xFF;
				++avg;
				*back++ = *q;
				if(back == end_queue) {
					back = &queue[0];
				}
			}
		}
	}
}

surface blur_alpha_surface(const surface &surf, int depth, bool optimize)
{
	if (surf == NULL) {
		return NULL;
	}

	surface res = clone_surface(surf);

	if(res == NULL) {
		std::cerr << "could not make neutral surface...\n";
		return NULL;
	}

	const int max_blur = 256;
	if(depth > max_blur) {
		depth = max_blur;
	}

	Uint32 queue[max_blur];
	const Uint32* end_queue = queue + max_blur;

	const Uint32 ff = 0xff;

	surface_lock lock(res);
	int x, y;
	for(y = 0; y < res->h; ++y) {
		const Uint32* front = &queue[0];
		Uint32* back = &queue[0];
		Uint32 alpha=0, red = 0, green = 0, blue = 0, avg = 0;
		Uint32* p = lock.pixels() + y*res->w;
		for(x = 0; x <= depth && x < res->w; ++x, ++p) {
			alpha += ((*p) >> 24)&0xFF;
			red += ((*p) >> 16)&0xFF;
			green += ((*p) >> 8)&0xFF;
			blue += (*p)&0xFF;
			++avg;
			*back++ = *p;
			if(back == end_queue) {
				back = &queue[0];
			}
		}

		p = lock.pixels() + y*res->w;
		for(x = 0; x < res->w; ++x, ++p) {
			*p = (std::min(alpha/avg,ff) << 24) | (std::min(red/avg,ff) << 16) | (std::min(green/avg,ff) << 8) | std::min(blue/avg,ff);
			if(x >= depth) {
				alpha -= ((*front) >> 24)&0xFF;
				red -= ((*front) >> 16)&0xFF;
				green -= ((*front) >> 8)&0xFF;
				blue -= *front&0xFF;
				--avg;
				++front;
				if(front == end_queue) {
					front = &queue[0];
				}
			}

			if(x + depth+1 < res->w) {
				Uint32* q = p + depth+1;
				alpha += ((*q) >> 24)&0xFF;
				red += ((*q) >> 16)&0xFF;
				green += ((*q) >> 8)&0xFF;
				blue += (*q)&0xFF;
				++avg;
				*back++ = *q;
				if(back == end_queue) {
					back = &queue[0];
				}
			}
		}
	}

	for(x = 0; x < res->w; ++x) {
		const Uint32* front = &queue[0];
		Uint32* back = &queue[0];
		Uint32 alpha=0, red = 0, green = 0, blue = 0, avg = 0;
		Uint32* p = lock.pixels() + x;
		for(y = 0; y <= depth && y < res->h; ++y, p += res->w) {
			alpha += ((*p) >> 24)&0xFF;
			red += ((*p) >> 16)&0xFF;
			green += ((*p) >> 8)&0xFF;
			blue += *p&0xFF;
			++avg;
			*back++ = *p;
			if(back == end_queue) {
				back = &queue[0];
			}
		}

		p = lock.pixels() + x;
		for(y = 0; y < res->h; ++y, p += res->w) {
			*p = (std::min(alpha/avg,ff) << 24) | (std::min(red/avg,ff) << 16) | (std::min(green/avg,ff) << 8) | std::min(blue/avg,ff);
			if(y >= depth) {
				alpha -= ((*front) >> 24)&0xFF;
				red -= ((*front) >> 16)&0xFF;
				green -= ((*front) >> 8)&0xFF;
				blue -= *front&0xFF;
				--avg;
				++front;
				if(front == end_queue) {
					front = &queue[0];
				}
			}

			if(y + depth+1 < res->h) {
				Uint32* q = p + (depth+1)*res->w;
				alpha += ((*q) >> 24)&0xFF;
				red += ((*q) >> 16)&0xFF;
				green += ((*q) >> 8)&0xFF;
				blue += (*q)&0xFF;
				++avg;
				*back++ = *q;
				if(back == end_queue) {
					back = &queue[0];
				}
			}
		}
	}

	return optimize ? makesure_neutral_surface(res) : res;
}

surface cut_surface(const surface &surf, SDL_Rect const &r)
{
	if (surf == NULL) {
		return NULL;
	}
	if (r.w <= 0 || r.h <= 0) {
		return NULL;
	}

	surface res = create_neutral_surface(r.w, r.h);

	size_t sbpp = surf->format->BytesPerPixel;
	size_t spitch = surf->pitch;
	size_t rbpp = res->format->BytesPerPixel;
	size_t rpitch = res->pitch;

	// compute the areas to copy
	SDL_Rect src_rect = r;
	SDL_Rect dst_rect = { 0, 0, r.w, r.h };

	if (src_rect.x < 0) {
		if (src_rect.x + src_rect.w <= 0)
			return res;
		dst_rect.x -= src_rect.x;
		dst_rect.w += src_rect.x;
		src_rect.w += src_rect.x;
		src_rect.x = 0;
	}
	if (src_rect.y < 0) {
		if (src_rect.y + src_rect.h <= 0)
			return res;
		dst_rect.y -= src_rect.y;
		dst_rect.h += src_rect.y;
		src_rect.h += src_rect.y;
		src_rect.y = 0;
	}

	if(src_rect.x >= surf->w || src_rect.y >= surf->h)
		return res;

	const_surface_lock slock(surf);
	surface_lock rlock(res);

	const Uint8* src = reinterpret_cast<const Uint8 *>(slock.pixels());
	Uint8* dest = reinterpret_cast<Uint8 *>(rlock.pixels());

	for(int y = 0; y < src_rect.h && (src_rect.y + y) < surf->h; ++y) {
		const Uint8* line_src  = src  + (src_rect.y + y) * spitch + src_rect.x * sbpp;
		Uint8* line_dest = dest + (dst_rect.y + y) * rpitch + dst_rect.x * rbpp;
		size_t size = src_rect.w + src_rect.x <= surf->w ? src_rect.w : surf->w - src_rect.x;

		assert(rpitch >= src_rect.w * rbpp);
		memcpy(line_dest, line_src, size * rbpp);
	}

	return res;
}

surface blend_surface(const surface &surf, double amount, Uint32 color, bool optimize)
{
	if (surf== NULL) {
		return NULL;
	}

	surface nsurf(clone_surface(surf));

	if(nsurf == NULL) {
		std::cerr << "could not make neutral surface...\n";
		return NULL;
	}

	{
		surface_lock lock(nsurf);
		Uint32* beg = lock.pixels();
		Uint32* end = beg + nsurf->w*surf->h;

		Uint8 red, green, blue, alpha;
		SDL_GetRGBA(color,nsurf->format,&red,&green,&blue,&alpha);

		red   = Uint8(red   * amount);
		green = Uint8(green * amount);
		blue  = Uint8(blue  * amount);

		amount = 1.0 - amount;

		while(beg != end) {
			Uint8 r, g, b, a;
			a = (*beg) >> 24;
			r = (*beg) >> 16;
			g = (*beg) >> 8;
			b = (*beg);

			r = Uint8(r * amount) + red;
			g = Uint8(g * amount) + green;
			b = Uint8(b * amount) + blue;

			*beg = (a << 24) | (r << 16) | (g << 8) | b;

			++beg;
		}
	}

	return optimize ? makesure_neutral_surface(nsurf) : nsurf;
}

surface flip_surface(const surface &surf, bool optimize)
{
	if (surf == NULL) {
		return NULL;
	}

	surface nsurf(clone_surface(surf));

	if (nsurf == NULL) {
		std::cerr << "could not make neutral surface...\n";
		return NULL;
	}

	{
		surface_lock lock(nsurf);
		Uint32* const pixels = lock.pixels();

		for(int y = 0; y != nsurf->h; ++y) {
			for(int x = 0; x != nsurf->w/2; ++x) {
				const int index1 = y*nsurf->w + x;
				const int index2 = (y+1)*nsurf->w - x - 1;
				std::swap(pixels[index1],pixels[index2]);
			}
		}
	}

	return optimize ? makesure_neutral_surface(nsurf) : nsurf;
}

surface flop_surface(const surface &surf, bool optimize)
{
	if (surf == NULL) {
		return NULL;
	}

	surface nsurf(clone_surface(surf));

	if(nsurf == NULL) {
		std::cerr << "could not make neutral surface...\n";
		return NULL;
	}

	{
		surface_lock lock(nsurf);
		Uint32* const pixels = lock.pixels();

		for(int x = 0; x != nsurf->w; ++x) {
			for(int y = 0; y != nsurf->h/2; ++y) {
				const int index1 = y*nsurf->w + x;
				const int index2 = (nsurf->h-y-1)*surf->w + x;
				std::swap(pixels[index1],pixels[index2]);
			}
		}
	}

	return optimize ? makesure_neutral_surface(nsurf) : nsurf;
}

surface create_compatible_surface(const surface &surf, int width, int height)
{
	if (surf == NULL) {
		return NULL;
	}

	if(width == -1)
		width = surf->w;

	if(height == -1)
		height = surf->h;

	surface s = SDL_CreateRGBSurface(SDL_SWSURFACE, width, height, surf->format->BitsPerPixel,
		surf->format->Rmask, surf->format->Gmask, surf->format->Bmask, surf->format->Amask);
	if (surf->format->palette) {
		SDL_SetPaletteColors(s->format->palette, surf->format->palette->colors, 0, surf->format->palette->ncolors);
	}
	return s;
}

cv::Mat imread(const std::string& path, uint32_t sdl_format)
{
	VALIDATE(!path.empty(), path);

    cv::Mat ret;
    surface surf(image::rose_get_image(path));
    if (surf.get() == nullptr) {
        return ret;
    }

    tsurface_2_mat_lock lock(surf);
	if (sdl_format == SDL_PIXELFORMAT_ARGB8888) {
		ret = lock.mat.clone();

	} else if (sdl_format == SDL_PIXELFORMAT_BGR888) {
		// BGRA --> BGR
		cv::cvtColor(lock.mat, ret, cv::COLOR_BGRA2BGR);

	} else {
		VALIDATE(false, "{imread}Don't support this format");
	}
    // BGRA --> GRAY
    // cv::cvtColor(ret, gray, cv::COLOR_BGRA2GRAY);
	return ret;
}

void imwrite(const surface& surf, const std::string& path)
{
	VALIDATE(surf.get(), null_str);
	VALIDATE(!path.empty(), null_str);

	if (surf->format->BytesPerPixel == 3) {
		// on little-end, if want to save 3 component, compare to argb, require swip r,b.
		// reference to surface(const cv::Mat& mat)
		tsurface_2_mat_lock lock(surf);
		cv::cvtColor(lock.mat, lock.mat, cv::COLOR_BGR2RGB);
	}

	if (SDL_IsFromRootPath(path.c_str())) {
		IMG_SavePNG(surf, path.c_str());
	} else {
		IMG_SavePNG(surf, (game_config::preferences_dir + "/" + path).c_str());
	}
}
/*
void imwrite(const texture& tex, const std::string& path)
{
	VALIDATE(tex.get(), null_str);
	VALIDATE(!path.empty(), null_str);

	int width, height;
	uint32_t format;
	SDL_QueryTexture(tex.get(), &format, NULL, &width, &height);

	surface dst = create_neutral_surface(width, height);
	{
		trender_target_lock target_lock(get_renderer(), tex);
		texture_clip_rect_setter clip_rect(NULL);
		surface_lock dst_lock(dst);
		SDL_RenderReadPixels(get_renderer(), NULL, format, dst->pixels, 4 * width);
	}

	if (SDL_IsFromRootPath(path.c_str())) {
		IMG_SavePNG(dst, path.c_str());
	} else {
		IMG_SavePNG(dst, (game_config::preferences_dir + "/" + path).c_str());
	}
}
*/
void imwrite_gray(const cv::Mat& src, const std::string& path)
{
    VALIDATE(src.rows > 0 && src.cols > 0 && src.channels() == 1, null_str);

    cv::Mat tmp;
	cv::cvtColor(src, tmp, cv::COLOR_GRAY2BGR);
	imwrite(tmp, path);
}
/*
surface save_texture_to_surface(const texture& tex)
{
	int width, height;
	uint32_t format;
	SDL_QueryTexture(tex.get(), &format, NULL, &width, &height);

	surface dst = create_neutral_surface(width, height);
	{
		trender_target_lock target_lock(get_renderer(), tex);
		texture_clip_rect_setter clip_rect(NULL);
		surface_lock dst_lock(dst);
		SDL_RenderReadPixels(get_renderer(), NULL, format, dst->pixels, 4 * width);
	}
	return dst;
}
*/
uint8_t* imwrite_mem(const surface& surf, int format, int* len_ptr)
{
	// if returned mem is valid, free it by SDL_free.
	VALIDATE(surf.get(), null_str);
#if defined(__APPLE__) && TARGET_OS_IPHONE
	VALIDATE(format == img_png, "On iOS, now only support img_png.");
#else
	VALIDATE(format == img_png || format == img_jpg, "Now only support img_png or img_jpg.");
#endif
	uint8_t* mem = nullptr;
	int len = 0, ret;
	int channels = surf->format->BytesPerPixel > 1? surf->format->BytesPerPixel - 1: 1;
	while (!len) {
		const int size = surf->w * surf->h * channels;
		mem = (uint8_t*)SDL_malloc(size);
		SDL_RWops* dst = SDL_RWFromMem(mem, size);
		if (format == img_png) {
			ret = IMG_SavePNG_RW(surf, dst, 0);
		} else {
			// jpg
			surface surf2;
			if (has_alpha_le(surf, 254)) {
				surf2 = create_neutral_surface(surf->w, surf->h);
				fill_surface(surf2, 0xffffffff);
				sdl_blit(surf, nullptr, surf2, nullptr);
			} else {
				surf2 = surf;
			}
			int quality = 93; // normal is 100. I want reduce size, so use less quality.
			ret = IMG_SaveJPG_RW(surf2, dst, 0, quality);
		}
		len = dst->hidden.mem.here - dst->hidden.mem.base;
		SDL_RWclose(dst);
		if (ret != 0) {
			// if fail, reason is mem too small normaly.
			SDL_free(mem);
			
			// if channels is twice surf->format->BytesPerPixel, think fail.
			if (channels == surf->format->BytesPerPixel * 2) {
				mem = nullptr;
				len = 0;
				break;
			}
			channels ++;
		}
	}
	*len_ptr = len;
	return mem;
}

surface imread_mem(const void* data, int size)
{
	VALIDATE(data != nullptr && size > 0, null_str);
	SDL_RWops* src = SDL_RWFromMem((void*)data, size);
	surface surf = IMG_Load_RW(src, 0);
	SDL_RWclose(src);
	if (surf) {
		surf = makesure_neutral_surface(surf);
	}
	return surf;
}

void fill_rect_alpha(SDL_Rect &rect, Uint32 color, Uint8 alpha, surface &target)
{
	if(alpha == SDL_ALPHA_OPAQUE) {
		sdl_fill_rect(target,&rect,color);
		return;
	} else if(alpha == SDL_ALPHA_TRANSPARENT) {
		return;
	}

	surface tmp(create_compatible_surface(target,rect.w,rect.h));
	if(tmp == NULL) {
		return;
	}

	SDL_Rect r = {0,0,rect.w,rect.h};
	sdl_fill_rect(tmp, &r, color);
	SDL_SetSurfaceBlendMode(tmp, SDL_BLENDMODE_BLEND);
	sdl_blit(tmp, NULL, target, &rect);
}
/*
surface get_surface_portion(const texture& src, SDL_Rect &area)
{
	if (src == NULL) {
		return NULL;
	}

	if (area.w <= 0 || area.h <= 0) {
		return NULL;
	}

	int src_w, src_h;
	Uint32 src_format;
	SDL_QueryTexture(src.get(), &src_format, NULL, &src_w, &src_h);
	// Check if there is something in the portion
	if (area.x >= src_w || area.y >= src_h || area.x + area.w < 0 || area.y + area.h < 0) {
		return NULL;
	}

	if (area.x + area.w > src_w) {
		area.w = src_w - area.x;
	}
	if (area.y + area.h > src_h) {
		area.h = src_h - area.y;
	}

	SDL_PixelFormat format2 = get_neutral_pixel_format();
	VALIDATE(src_format == get_neutral_pixel_format().format, null_str);

	// use same format as the source (almost always the screen)
	surface dst = create_neutral_surface(area.w, area.h);
	if (dst == NULL) {
		return NULL;
	}

	{
		surface_lock dst_lock(dst);
		SDL_RenderReadPixels(get_renderer(), &area, src_format, dst->pixels, 4 * area.w);
		// if app is in background, SDL_RenderReadPixels will be fail(android).
	}
	return dst;
}
*/
surface get_surface_portion2(const surface &src, SDL_Rect &area)
{
	if (src == NULL) {
		return NULL;
	}

	if (area.w <= 0 || area.h <= 0) {
		return NULL;
	}

	// Check if there is something in the portion
	if (area.x >= src->w || area.y >= src->h || area.x + area.w < 0 || area.y + area.h < 0) {
		return NULL;
	}

	if (area.x + area.w > src->w) {
		area.w = src->w - area.x;
	}
	if (area.y + area.h > src->h) {
		area.h = src->h - area.y;
	}

	VALIDATE(is_neutral_surface(src), null_str);

	// use same format as the source (almost always the screen)
	surface dst = create_compatible_surface(src, area.w, area.h);
	if (dst == NULL) {
		std::cerr << "Could not create a new surface in get_surface_portion()\n";
		return NULL;
	}

	sdl_blit(src, &area, dst, NULL);
	return dst;
}

namespace {

struct not_alpha
{
	not_alpha() {}

	// we assume neutral format
	bool operator()(Uint32 pixel) const {
		Uint8 alpha = pixel >> 24;
		return alpha != 0x00;
	}
};

}

SDL_Rect get_non_transparent_portion(const surface &surf)
{
	SDL_Rect res = {0,0,0,0};
	surface nsurf(clone_surface(surf));
	if(nsurf == NULL) {
		std::cerr << "failed to make neutral surface\n";
		return res;
	}

	const not_alpha calc;

	surface_lock lock(nsurf);
	const Uint32* const pixels = lock.pixels();

	int n;
	for(n = 0; n != nsurf->h; ++n) {
		const Uint32* const start_row = pixels + n*nsurf->w;
		const Uint32* const end_row = start_row + nsurf->w;

		if(std::find_if(start_row,end_row,calc) != end_row)
			break;
	}

	res.y = n;

	for(n = 0; n != nsurf->h-res.y; ++n) {
		const Uint32* const start_row = pixels + (nsurf->h-n-1)*surf->w;
		const Uint32* const end_row = start_row + nsurf->w;

		if(std::find_if(start_row,end_row,calc) != end_row)
			break;
	}

	// The height is the height of the surface,
	// minus the distance from the top and
	// the distance from the bottom.
	res.h = nsurf->h - res.y - n;

	for(n = 0; n != nsurf->w; ++n) {
		int y;
		for(y = 0; y != nsurf->h; ++y) {
			const Uint32 pixel = pixels[y*nsurf->w + n];
			if(calc(pixel))
				break;
		}

		if(y != nsurf->h)
			break;
	}

	res.x = n;

	for(n = 0; n != nsurf->w-res.x; ++n) {
		int y;
		for(y = 0; y != nsurf->h; ++y) {
			const Uint32 pixel = pixels[y*nsurf->w + surf->w - n - 1];
			if(calc(pixel))
				break;
		}

		if(y != nsurf->h)
			break;
	}

	res.w = nsurf->w - res.x - n;

	return res;
}

bool operator==(const SDL_Rect& a, const SDL_Rect& b)
{
	return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
}

bool operator!=(const SDL_Rect& a, const SDL_Rect& b)
{
	return !operator==(a,b);
}

/*
// NDK's llvm doesn't support below std::set format.
bool operator<(const SDL_Rect& a, const SDL_Rect& b)
{
	if (a.x != b.x) {
		return a.x < b.x;
	}
	if (a.y != b.y) {
		return a.y < b.y;
	}
	if (a.w != b.w) {
		return a.w < b.w;
	}
	return a.h < b.h;
}
*/

bool operator==(const SDL_Color& a, const SDL_Color& b) {
	return a.r == b.r && a.g == b.g && a.b == b.b;
}

bool operator!=(const SDL_Color& a, const SDL_Color& b) {
	return !operator==(a,b);
}

SDL_Color inverse(const SDL_Color& color) {
	SDL_Color inverse;
	inverse.r = 255 - color.r;
	inverse.g = 255 - color.g;
	inverse.b = 255 - color.b;
	inverse.a = 0;
	return inverse;
}

void draw_rectangle(int x, int y, int w, int h, Uint32 color, surface target)
{

	SDL_Rect top = create_rect(x, y, w, 1);
	SDL_Rect bot = create_rect(x, y + h - 1, w, 1);
	SDL_Rect left = create_rect(x, y, 1, h);
	SDL_Rect right = create_rect(x + w - 1, y, 1, h);

	sdl_fill_rect(target,&top,color);
	sdl_fill_rect(target,&bot,color);
	sdl_fill_rect(target,&left,color);
	sdl_fill_rect(target,&right,color);
}

void draw_distinguish_rectangle(const SDL_Rect& rect, int long_size, int short_size, uint32_t color, surface target)
{
	VALIDATE(long_size > 0 && short_size > 0, null_str);

	std::vector<SDL_Rect> rects;
	const int s1 = long_size;
	const int s2 = short_size;
	const SDL_Point O{rect.x, rect.y};
	// top
	rects.push_back(::create_rect(O.x, O.y, s1, s2));
	rects.push_back(::create_rect(O.x, O.y, s2, s1));
	rects.push_back(::create_rect(O.x + rect.w - s1, O.y, s1, s2));
	rects.push_back(::create_rect(O.x + rect.w - s2, O.y + s2, s2, s1));

	// bottom
	rects.push_back(::create_rect(O.x, O.y + rect.h - s1, s2, s1));
	rects.push_back(::create_rect(O.x, O.y + rect.h - s2, s1, s2));
	rects.push_back(::create_rect(O.x + rect.w - s2, O.y + rect.h - s1, s2, s1));
	rects.push_back(::create_rect(O.x + rect.w - s1, O.y + rect.h - s2, s1, s2));

	for (std::vector<SDL_Rect>::const_iterator it = rects.begin(); it != rects.end(); ++ it) {
		SDL_FillRect(target, &*it, color);
	}
}

void draw_centered_on_background(surface surf, const SDL_Rect& rect, const SDL_Color& color, surface target)
{
	clip_rect_setter clip_setter(target, &rect);

	Uint32 col = SDL_MapRGBA(target->format, color.r, color.g, color.b, color.a);
	//TODO: only draw background outside the image
	SDL_Rect r = rect;
	sdl_fill_rect(target, &r, col);

	if (surf != NULL) {
		r.x = rect.x + (rect.w-surf->w)/2;
		r.y = rect.y + (rect.h-surf->h)/2;
		sdl_blit(surf, NULL, target, &r);
	}
}
/*
void blit_integer_surface(int integer, surface& to, int x, int y)
{
	const int digit_width = 8;
	const int digit_height = 12;
	if (to->w < 8) {
		return;
	}
	if (to->h < digit_height) {
		return;
	}
	if (integer < 0) {
		integer *= -1;
	}

	std::stringstream ss;
	SDL_Rect dst_clip = create_rect(x, y, 0, 0);

	int digit, max = 10;
	while (max <= integer) {
		max *= 10;
	}

	do {
		max /= 10;
		if (max) {
			digit = integer / max;
			integer %= max;
		} else {
			digit = integer;
			integer = 0;
		}

		ss.str("");
		ss << "misc/digit.png~CROP(" << (8 * digit) << ", 0, 8, 12)";
		sdl_blit(image::get_image(ss.str()), NULL, to, &dst_clip);
		dst_clip.x += digit_width;
		if (dst_clip.x > to->w) {
			break;
		}
	} while (max > 1);
}

surface generate_integer_surface(int integer)
{
	const int digit_width = 8;
	const int digit_height = 12;

	if (integer < 0) {
		integer *= -1;
	}

	std::stringstream ss;
	SDL_Rect dst_clip = create_rect(0, 0, 0, 0);

	int digit, digits = 1, max = 10;
	while (max <= integer) {
		max *= 10;
		digits ++;
	}

	surface result = create_neutral_surface(digits * digit_width, digit_height);

	do {
		max /= 10;
		if (max) {
			digit = integer / max;
			integer %= max;
		} else {
			digit = integer;
			integer = 0;
		}

		VALIDATE(dst_clip.x < result->w, null_str);

		ss.str("");
		ss << "misc/digit.png~CROP(" << (8 * digit) << ", 0, 8, 12)";
		sdl_blit(image::get_image(ss.str()), nullptr, result, &dst_clip);
		dst_clip.x += digit_width;

	} while (max > 1);

	VALIDATE(dst_clip.x == result->w, null_str);

	return result;
}

surface generate_pip_surface(surface& bg, surface& fg)
{
	if (!bg) {
		return surface();
	}
	surface result = clone_surface(bg);
	if (fg) {
		SDL_Rect dst_clip = create_rect(0, 0, 0, 0);
		if (result->w > fg->w) {
			dst_clip.x = (result->w - fg->w) / 2;
		}
		if (result->h > fg->h) {
			dst_clip.y = (result->h - fg->h) / 2;
		}
		sdl_blit(fg, NULL, result, &dst_clip);
	}

	return result;
}

surface generate_pip_surface(int width, int height, const std::string& bg, const std::string& fg)
{
	surface bg_surf = image::get_image(bg);
	surface fg_surf = image::get_image(fg);
	surface result = generate_pip_surface(bg_surf, fg_surf);

	if (width && height) {
		result = scale_surface(result, width, height);
	}
	return result;
}

surface generate_surface(int width, int height, const std::string& img, int integer, bool greyscale)
{
	surface surf = image::get_image(img);
	if (!surf) {
		return surf;
	}

	if (greyscale) {
		surf = greyscale_image(surf);
	}
	surf = scale_surface(surf, width, height);

	if (integer > 0) {
		blit_integer_surface(integer, surf, 0, 0);
	}
	return surf;
}
*/
//
// circle, arc function
//
// extract pixels from surf to circle_pixels_
tarc_pixel* circle_calculate_pixels(surface& surf, int* valid_pixels)
{
	VALIDATE(surf->w == surf->h, null_str);
	const int diameter = surf->w;

	surface_lock lock(surf);
	Uint32* beg = lock.pixels();
	Uint32* end = beg + diameter * diameter;

	int circle_valid_pixels = 0;
	while (beg != end) {
		Uint8 alpha = (*beg) >> 24;
		if (alpha) {
			circle_valid_pixels ++;
		}
		++ beg;
	}

	tarc_pixel* circle_pixels = NULL;
	if (circle_valid_pixels) {
		circle_pixels = (tarc_pixel*)malloc(circle_valid_pixels * sizeof(tarc_pixel));
		beg = lock.pixels();
		int at = 0;
		const int originx = diameter / 2;
		const int originy = originx;
		int diffx, diffy;
		for (int row = 0; row < diameter; row ++) {
			for (int col = 0; col < diameter; col ++) {
				if (beg[row * diameter + col] >> 24) {
					tarc_pixel* pixel = circle_pixels + at;
					pixel->x = col;
					pixel->y = row;

					if (col >= originx && row < originy) {
						diffx = col - originx;
						diffy = originy - row;
						pixel->degree = atan(1.0 * diffx / diffy) * 180 / M_PI;

					} else if (col >= originx && row >= originy) {
						diffx = col - originx;
						diffy = row - originy;
						pixel->degree = atan(1.0 * diffy / diffx) * 180 / M_PI + 90;

					} else if (col < originx && row >= originy) {
						diffx = originx - col;
						diffy = row - originy;
						pixel->degree = atan(1.0 * diffx / diffy) * 180 / M_PI + 180;

					} else if (col < originx && row < originy) {
						diffx = originx - col;
						diffy = originy - row;
						pixel->degree = atan(1.0 * diffy / diffx) * 180 / M_PI + 270;
					}

					at ++;
				}
			}
		}
		VALIDATE(at == circle_valid_pixels, null_str);
	}
	if (valid_pixels) {
		*valid_pixels = circle_valid_pixels;
	}
	return circle_pixels;
}

// erase_col: ARGB
void circle_draw_arc(surface& surf, tarc_pixel* circle_pixels, const int circle_valid_pixels, int start, int stop, Uint32 erase_col)
{
	VALIDATE(start >= 0 && start < 360 && stop >= 0 && stop < 360, null_str);
	const int diameter = surf->w;
	surface_lock lock(surf);

	Uint32* beg = lock.pixels();
	for (int at = 0; at < circle_valid_pixels; at ++) {
		const tarc_pixel& coor = circle_pixels[at];
		if (start <= stop) {
			if (!(coor.degree >= start && coor.degree <= stop)) {
				beg[coor.y * diameter + coor.x] = erase_col;
			}
		} else {
			if (coor.degree < start && coor.degree > stop) {
				beg[coor.y * diameter + coor.x] = erase_col;
			}
		}
	}
}

// Calculate the angle of OA to OB, angle value is between 0 and 180. 
// clockwise indicates the direction of rotation. 
double calculate_line_angle(bool image_view, const SDL_Point& O, const SDL_Point& A, const SDL_Point& B, bool& clockwise)
{
	double dx1 = A.x - O.x;
	double dy1 = A.y - O.y;
	double dx2 = B.x - O.x;
	double dy2 = B.y - O.y;

	// reference to  https://blog.csdn.net/u012041523/article/details/25151063
	double angle_line = (dx1*dx2 + dy1 * dy2) / sqrt((dx1*dx1 + dy1 * dy1)*(dx2*dx2 + dy2 * dy2) + 1e-10);
	double angle = acos(angle_line) * 180 / CV_PI;

	// how to judge direction of ration, reference to https://blog.csdn.net/hy3316597/article/details/52732963
	// positive is counterclockwise, negative is clockwise.
	// When judging direction, need O as the origin, so need to use DELTA value.
	int val = dx1 * dy2 - dy1 * dx2;
	// int val = A.x * B.y - A.y * B.x;
	clockwise = val < 0;
	if (image_view) {
		// on image view: for y, top to bottom is increase.
		// else on math view, from top to bottom, y is decrease.
		clockwise = !clockwise;
	}

	return angle;
}

cv::Mat rotate_mat(const cv::Mat& src, double rotationAngle, SDL_Point* points, int count)
{
	if (KDL_Equal(rotationAngle, 0.0)) {
		// whay return src.clone() not src?
		// ---caller often pass tsurface_2_mat.mat as src, and get surface with this returned cv:Mat.
		//    make returned surface surface::surface(const cv::Mat& mat, int pitch), and mat.u isn't nullptr.
		return src;
	}

	// reference https://blog.csdn.net/bigFatCat_Tom/article/details/94719156
	double radian = rotationAngle * CV_PI / 180.; // 弧度
	double a = sin(radian), b = cos(radian);
	const int width = src.cols;
	const int height = src.rows;
	const int width_rotate = int(height * fabs(a) + width * fabs(b));
	const int height_rotate = int(width * fabs(a) + height * fabs(b));

	cv::Point2f center2;
	center2.x = float(src.cols / 2.0 - 0.5);
	center2.y = float(src.rows / 2.0 - 0.5);

	cv::Mat M1 = cv::getRotationMatrix2D(center2, rotationAngle, 1.0); // 求得旋转矩阵
	// cv::Mat M1 = cv::getRotationMatrix2D(cv::Point(pointAdjust[0].x, pointAdjust[0].y), rotationAngle, 1.0); //求得旋转矩阵
	// cv::warpAffine(src, drawingRotation, M1, drawingRotation.size());

	cv::Point2f srcPoints1[3];
	cv::Point2f dstPoints1[3];
 
	srcPoints1[0] = cv::Point2i(0, 0);
	srcPoints1[1] = cv::Point2i(0, src.rows);
	srcPoints1[2] = cv::Point2i(src.cols, 0);
 
	dstPoints1[0] = cv::Point2i((width_rotate - width)/2 , (height_rotate - height)/2);
	dstPoints1[1] = cv::Point2i((width_rotate - width)/2 , src.rows + (height_rotate - height)/2);
	dstPoints1[2] = cv::Point2i(src.cols + (width_rotate - width)/2, (height_rotate - height)/2);
 
	cv::Mat M2 = getAffineTransform(srcPoints1, dstPoints1);
	
	M1.at<double>(0, 2) = M1.at<double>(0, 2) + M2.at<double>(0, 2);
	M1.at<double>(1, 2) = M1.at<double>(1, 2) + M2.at<double>(1, 2);
 
	// Over test, set up fill color does not have effect.
	// for example, test 255(white), but after warpAffine, ther are changed to 0(black).
	// cv::Mat drawingRotation(width_rotate, height_rotate, CV_8UC1, cv::Scalar(0xff));
	cv::Mat drawingRotation;
	cv::warpAffine(src, drawingRotation, M1, cv::Size(width_rotate, height_rotate));

	if (points != nullptr) {
		VALIDATE(count > 0, null_str);
		double m00 = M1.at<double>(0, 0);
		double m01 = M1.at<double>(0, 1);
		double m02 = M1.at<double>(0, 2);
		double m10 = M1.at<double>(1, 0);
		double m11 = M1.at<double>(1, 1);
		double m12 = M1.at<double>(1, 2);

		for (int at = 0; at < count; at ++) {
			SDL_Point& pt = points[at];
			int src_x = pt.x;
			int src_y = pt.y;
			pt.x = m00 * src_x + m01 * src_y + m02 + 0.4;
			pt.y = m10 * src_x + m11 * src_y + m12 + 0.4;
		}
	}

	return drawingRotation;
}

// @rotationAngle[IN]. Counterclockwise is positive and clockwise is negative, same as cv::getRotationMatrix2D.
// @points[IN, OUT]. [IN]cooridate in src. [OUT]coordiate in dst.
// always rotate base on center of src.
surface rotate_surface(const surface& src, double rotationAngle, SDL_Point* points, int count)
{
	if (!IN_MAIN_THREAD()) {
		int ii = 0;
	}

	if (rotationAngle == 0) {
		return src;
	}

	tsurface_2_mat_lock lock(src);
	return rotate_mat(lock.mat, rotationAngle, points, count);
}

SDL_Rect enlarge_rect(const SDL_Rect& src, int left, int right, int top, int bottom, int max_width, int max_height)
{
	VALIDATE(src.w >= 0 && src.h >= 0 && left >= 0 && right >= 0 && top >= 0 && bottom >= 0 && max_width > 0 && max_height > 0, null_str);
	int min_x = src.x - left;
	int max_xplush1 = src.x + src.w + right;
	int min_y = src.y - top;
	int max_yplush1 = src.y + src.h + bottom;

	if (min_x < 0) {
		min_x = 0;
	}
	if (max_xplush1 > max_width) {
		max_xplush1 = max_width;
	}
	if (min_y < 0) {
		min_y = 0;
	}
	if (max_yplush1 > max_height) {
		max_yplush1 = max_height;
	}
	return SDL_Rect{min_x, min_y, max_xplush1 - min_x, max_yplush1 - min_y};
}

surface u8_data_2_argb_surf(const uint8_t* data, int width, int height)
{
    int channels = 4;
    int pos = 0;
    SDL_Surface* photo = SDL_CreateRGBSurface(0, width, height, channels * 8,
			0xFF0000, 0xFF00, 0xFF, 0xFF000000); // SDL_PIXELFORMAT_ARGB8888
	uint32_t* pixels = (uint32_t*)photo->pixels;
    memset(pixels, 0, photo->w * photo->h * channels);
    for (int y = 0; y < height; y ++) {
		for (int x = 0; x < width; x ++) {
			int i = x + y * width;
            uint8_t u8 = data[pos];
            pixels[pos ++] = posix_mku32(posix_mku16(u8, u8), posix_mku16(u8, 0xff));
		}
    }
    VALIDATE(pos == width * height, null_str);
    // surface result(photo);
    return photo;
}

static const unsigned char costmap_2d_NO_INFORMATION = 255;
static const unsigned char costmap_2d_LETHAL_OBSTACLE = 254;
static const unsigned char costmap_2d_INSCRIBED_INFLATED_OBSTACLE = 253;
static const unsigned char costmap_2d_FREE_SPACE = 0;

surface u8_data_2_cell_value_surf(const uint8_t* map_data, int margin_x, int margin_y, int width, int height, int map_type, const std::set<int64_t>* green_set, const std::set<int64_t>* blue_set)
{
    const bool v_flip = MAPTYPE_IS_ROSMAP(map_type);
    bool empty_NO_INFORMATION = MAPTYPE_IS_ROSMAP(map_type);

    const int cell_size = 16;
    SDL_Surface* photo = u8_data_2_cell_surf(0xffffffff, map_data, margin_x, margin_y, width, height, cell_size, 0xff788b8a, 0, map_type, nullptr);

    surface text_surf;
    SDL_Rect dstrect;
    const int font_size = 9;
	const SDL_Color red_color = uint32_to_color(0xffff0000); // default color. red
	const SDL_Color& green_color = font::GOOD_COLOR; // green
	const SDL_Color& blue_color = font::BLUE_COLOR; // blue

	SDL_Color font_color;
    for (int y = 0; y < height; y ++) {
		for (int x = 0; x < width; x ++) {
            int i = x + (v_flip? (height - y - 1): y) * width;
            int raw_u8 = map_data[i];
            if (empty_NO_INFORMATION && raw_u8 == (int)costmap_2d_NO_INFORMATION) {
                continue;
            }
			font_color = red_color;
			int64_t i64 = v_flip? posix_mki64(x, height - y - 1): posix_mki64(x, y);
			if (green_set != nullptr && green_set->count(i64)) {
				font_color = green_color;

			} else if (blue_set != nullptr && blue_set->count(i64)) {
				font_color = blue_color;
			}
            text_surf = font::rose_get_rendered_text(str_cast(raw_u8), 0, font_size, font_color); // 14
            dstrect.x = margin_x + x * cell_size;
            dstrect.y = margin_y + y * cell_size;
            dstrect.w = text_surf->w;
            dstrect.h = text_surf->h;
            SDL_BlitSurface(text_surf.get(), nullptr, photo, &dstrect);
        }
    }
    
    return photo;
}

surface overlay_digits_to_surf(const uint8_t* src_pixels, int src_width, int src_height, int src_channels, const std::vector<tsurf_overlay>& overlays)
{
	VALIDATE(src_pixels != nullptr, null_str);
	VALIDATE(src_channels == 1 || src_channels == 3 || src_channels == 4, null_str);

	const int cells = src_width * src_height;
	// VALIDATE(cells <= 640 * 480, null_str);
	// VALIDATE(cells <= 640 * 720, null_str); // save png/jpg fail

	// VALIDATE(value_data != nullptr, null_str);
	// VALIDATE(value_bytes == 1 || value_bytes == 2 || value_bytes == 4, null_str);

	const int cell_size = 18;
	const int channels = 4;
    SDL_Surface* dst = SDL_CreateRGBSurface(0, src_width * cell_size, src_height * cell_size, channels * 8,
			0xFF0000, 0xFF00, 0xFF, 0xFF000000); // SDL_PIXELFORMAT_ARGB8888
	const int dst_width = dst->w;
	const int dst_height = dst->h;
	uint32_t* dst_pixels = (uint32_t*)dst->pixels;

	int src_pos = 0;
	{
		uint32_t cell_val;
		int dst_pos = 0;
		for (int y = 0; y < src_height; y ++) {
			for (int x = 0; x < src_width; x ++) {
				int src_index = x + y * src_width;

				if (src_channels == 1) {
					uint8_t u8 = src_pixels[src_pos];
					cell_val = posix_mku32(posix_mku16(u8, u8), posix_mku16(u8, 0xff));

				} else if (src_channels == 3) {
					const uint8_t* src_data = src_pixels + src_pos;
					cell_val = posix_mku32(posix_mku16(src_data[0], src_data[1]), posix_mku16(src_data[2], 0xff));

				} else {
					VALIDATE(src_channels == 4, null_str);
					const uint8_t* src_data = src_pixels + src_pos;
					cell_val = posix_mku32(posix_mku16(src_data[0], src_data[1]), posix_mku16(src_data[2], src_data[3]));
				}
				

				for (int row = 0; row < cell_size; row ++) {
					int to_index = (y * cell_size + row) * dst_width + x * cell_size;
					for (int col = 0; col < cell_size; col ++) {
						dst_pixels[to_index + col] = cell_val;
					}
				}

				src_pos += src_channels;
                dst_pos += cell_size * cell_size;
			}
		}

		VALIDATE(src_pos == cells * src_channels, null_str);
		VALIDATE(dst_pos == dst_width * dst_height, null_str);
	}


	const uint32_t middle_line_color = 0xff00ff00;
	const uint32_t other_line_color = 0xff0000ff;
	// horizontal line: 1/4, 1/2, 3/4
	for (int x = 0; x < dst_width; x ++) {
		int index = dst_height / 4 * dst_width + x;
		*(dst_pixels + index) = other_line_color;

		index = dst_height / 2 * dst_width + x;
		*(dst_pixels + index) = middle_line_color;

		index = dst_height * 3 / 4 * dst_width + x;
		*(dst_pixels + index) = other_line_color;
	}

	// vertical line: : 1/4, 1/2, 3/4
	for (int y = 0; y < dst_height; y ++) {
		int index = y * dst_width + dst_width / 4;
		*(dst_pixels + index) = other_line_color;

		index = y * dst_width + dst_width / 2;
		*(dst_pixels + index) = middle_line_color;

		index = y * dst_width + dst_width * 3 / 4;
		*(dst_pixels + index) = other_line_color;
	}

    surface text_surf;
    SDL_Rect dstrect;
    const int font_size = 7; // 9
	const int height_bonus = -4;
	int next_y_overlay_offset = height_bonus / 2;
	int value = 0;

	for (std::vector<tsurf_overlay>::const_iterator it = overlays.begin(); it != overlays.end(); ++ it) {
		const tsurf_overlay& overlay = *it;
		const uint8_t* data = overlay.data;

		int this_max_y_height = 0;
		src_pos = 0;
		SDL_Color font_color = uint32_to_color(overlay.font_color);

		for (int y = 0; y < src_height; y ++) {
			for (int x = 0; x < src_width; x ++) {
				// int index = x + y * src_width * overlay.per_bytes;

				if (overlay.per_bytes == 1) {
					value = overlay.data[src_pos];

				} else if (overlay.per_bytes == 2) {
					if (overlay.allow_negative) {
						value = posix_mki16(overlay.data[src_pos], overlay.data[src_pos + 1]);
					} else {
						value = posix_mku16(overlay.data[src_pos], overlay.data[src_pos + 1]);
					}

				} else {
					VALIDATE(src_channels == 4, null_str);
					const int* data_ptr = (const int*)(overlay.data + src_pos);
					value = *data_ptr;
				}
				src_pos += overlay.per_bytes;

				if (!overlay.has_nposm_value || value != overlay.nposm_value) {
					text_surf = font::rose_get_rendered_text(str_cast(value), 0, font_size, font_color); // 14
				} else {
					text_surf = font::rose_get_rendered_text("--", 0, font_size, font_color); // 14
				}

				dstrect.x = x * cell_size;
				dstrect.y = y * cell_size + next_y_overlay_offset;
				dstrect.w = text_surf->w;
				dstrect.h = text_surf->h;
				SDL_BlitSurface(text_surf.get(), nullptr, dst, &dstrect);

				if (dstrect.h > this_max_y_height) {
					this_max_y_height = dstrect.h + height_bonus;
				}
			}
		}
		VALIDATE(src_pos == cells * overlay.per_bytes, null_str);
		next_y_overlay_offset += this_max_y_height;
	}

    return dst;
}

void surf_overlay_mark_inplace(surface& surf, uint32_t font_color, int margin_x, int margin_y, int cell_size, bool v_flip, const std::string& bottom_text)
{
	const int block_size = 10;
	const int width = (surf->w - margin_x - margin_x) / cell_size;
	const int height = (surf->h - margin_y - margin_y) / cell_size;

	surface text_surf;
    SDL_Rect dstrect;
    const int font_size = 9;

	surface_lock lock(surf);
	Uint32* pixels = lock.pixels();

	// x-remark, every 'block_size' cell
    for (int at = block_size; at < width; at += block_size) {
		int at2 = at * cell_size;
		text_surf = font::rose_get_rendered_text(str_cast(at), 0, font_size, uint32_to_color(font_color)); // 14
        dstrect.x = margin_x + at * cell_size;
        dstrect.y = 0;
        dstrect.w = text_surf->w;
        dstrect.h = text_surf->h;
        SDL_BlitSurface(text_surf.get(), nullptr, surf.get(), &dstrect);
    }

    // y-remark, every 'block_size' cell
    if (v_flip) {
        for (int at = height - 1 - block_size; at > 0; at -= block_size) {
            // "+ cell_size - 1"? ---cell's first line from bottom to top.
            // int y_offset = (margin_y + at * cell_size + cell_size - 1) * pixel_pitch;
			int y_offset = margin_y + at * cell_size + cell_size - 1;

			int at2 = at * cell_size;
			text_surf = font::rose_get_rendered_text(str_cast(height - 1 - at), 0, font_size, uint32_to_color(font_color)); // 14
			dstrect.x = 0;
			dstrect.y = y_offset - text_surf->h / 2;
			dstrect.w = text_surf->w;
			dstrect.h = text_surf->h;
			SDL_BlitSurface(text_surf.get(), nullptr, surf.get(), &dstrect);
        }

    } else {
        for (int at = block_size; at < height; at += block_size) {
			int y_offset = margin_y + at * cell_size;

			int at2 = at * cell_size;
			text_surf = font::rose_get_rendered_text(str_cast(at), 0, font_size, uint32_to_color(font_color)); // 14
			dstrect.x = 0;
			dstrect.y = y_offset - text_surf->h / 2;
			dstrect.w = text_surf->w;
			dstrect.h = text_surf->h;
			SDL_BlitSurface(text_surf.get(), nullptr, surf.get(), &dstrect);
        }
    }

	if (!bottom_text.empty()) {
		const int font_size = 9;
		uint32_t font_color = 0xff000000;
		surface text_surf = font::rose_get_rendered_text(bottom_text, 0, font_size, uint32_to_color(font_color)); // 14
		SDL_Rect dstrect;
		dstrect.x = (surf->w - text_surf->w) / 2;
		dstrect.y = surf->h - text_surf->h;
		dstrect.w = text_surf->w;
		dstrect.h = text_surf->h;
		SDL_BlitSurface(text_surf.get(), nullptr, surf.get(), &dstrect);
	}
}

surface surf_overlay_mark(const surface& src, uint32_t font_color, int margin_x, int margin_y, int cell_size, bool v_flip, const std::string& bottom_text)
{
	surface surf = clone_surface(src);
	surf_overlay_mark_inplace(surf, font_color, margin_x, margin_y, cell_size, v_flip, bottom_text);
	return surf;
}

void u8_data_fill_cell_val(int margin_x, int margin_y, int x, int y, int pixel_pitch, int cell_size, uint32_t* pixels, uint32_t val, bool avg)
{
    for (int row = 0; row < cell_size; row ++) {
        int to_index = (margin_y + (y * cell_size + row)) * pixel_pitch + (margin_x + x * cell_size);
        for (int col = 0; col < cell_size; col ++) {
            if (avg) {
/*
                uint32_t r = posix_hi8(posix_lo16(pixels[to_index + col]));
                uint8_t r2 = (r + posix_hi8(posix_lo16(val))) / 2;
                uint32_t g = posix_lo8(posix_hi16(pixels[to_index + col]));
                uint8_t g2 = (r + posix_lo8(posix_hi16(val))) / 2;
                uint32_t b = posix_hi8(posix_hi16(pixels[to_index + col]));
                uint8_t b2 = (r + posix_hi8(posix_hi16(val))) / 2;
*/
                uint32_t r = posix_lo8(posix_hi16(pixels[to_index + col]));
                uint8_t r2 = (r + posix_lo8(posix_hi16(val))) / 2;

                uint32_t g = posix_hi8(posix_lo16(pixels[to_index + col]));
                uint8_t g2 = (g + posix_hi8(posix_lo16(val))) / 2;

                uint32_t b = posix_lo8(posix_lo16(pixels[to_index + col]));
                uint8_t b2 = (b + posix_lo8(posix_lo16(val))) / 2;

                pixels[to_index + col] = posix_mku32(posix_mku16(g2, b2), posix_mku16(r2, 0xff));

            } else {
                pixels[to_index + col] = val;
            }
        }
    }
}

SDL_Surface* u8_data_2_cell_surf(uint32_t def_value, const uint8_t* map_data, const int margin_x, int margin_y, int width, int height, int cell_size, 
    uint32_t block_line_color, uint32_t cell_line_color, int map_type, const std::map<uint8_t, uint32_t>* palette)
{
    // uint32_t def_value = 0x80ffffff;
    VALIDATE(width > 0 && height > 0, null_str);
    const bool v_flip = MAPTYPE_IS_ROSMAP(map_type);
    bool NO_INFORMATION_val0 = map_type == maptype_denoising;

    const int OccupancyGrid_threshold_occupied = 65;
    const int OccupancyGrid_threshold_free = 49;

    const int pixel_pitch = margin_x + width * cell_size + margin_x;
    const int size_y2 = margin_y + height * cell_size + margin_y;

    const int channels = 4;
    // const int cell_size = 16;
    int pos = margin_y * pixel_pitch; // top margin
    SDL_Surface* photo = SDL_CreateRGBSurface(0, pixel_pitch, size_y2, channels * 8,
			0xFF0000, 0xFF00, 0xFF, 0xFF000000); // SDL_PIXELFORMAT_ARGB8888
	uint32_t* pixels = (uint32_t*)photo->pixels;

    const int piexl_count = photo->w * photo->h;
    if ((def_value & 0xff000000) != 0) {
        for (int at = 0; at < piexl_count; at ++) {
            pixels[at] = def_value;
        }
    } else {
        memset(pixels, 0, piexl_count * channels);
    }

    uint32_t cell_val;
    for (int y = 0; y < height; y ++) {
        if (y != 0) {
            pos += margin_x * cell_size; // right margin
        }
        pos += margin_x * cell_size; // left_margin
		for (int x = 0; x < width; x ++) {
			int i = x + (v_flip? (height - y - 1): y) * width;
            uint8_t u8 = map_data[i];
            int8_t i8 = map_data[i];

            if (map_type == maptype_OccupancyGrid) {
                if (i8 < 0) {
                    // VALIDATE(raw_u8 == -1, null_str);
                    cell_val = 0xff6a817e;
                    // u8 = 0xff;

                } else if (i8 <= OccupancyGrid_threshold_free) { // [0,free)
				    // u8 = 254;
                    u8 = 0xd0;
                    cell_val = posix_mku32(posix_mku16(u8, u8), posix_mku16(u8, 0xff));

			    } else if (i8 >= OccupancyGrid_threshold_occupied) { // (occ,255]
				    u8 = 0;
                    cell_val = posix_mku32(posix_mku16(u8, u8), posix_mku16(u8, 0xff));

			    } else { //occ [0.25, 0.65]
				    // u8 = 0xc0;
                    // u8 = 0xd0 - (threshold_occupied_ - raw_u8) * 3;
                    u8 = 0x90;
                    cell_val = posix_mku32(posix_mku16(u8, u8), posix_mku16(u8, 0xff));
			    }

            } else if (map_type == maptype_costmap) {
                if (u8 == costmap_2d_NO_INFORMATION) {
                    cell_val = 0xff6a817e;

                } else if (u8 == costmap_2d_LETHAL_OBSTACLE) {
                    cell_val = 0xffd427d9;

                } else if (u8 == costmap_2d_INSCRIBED_INFLATED_OBSTACLE) {
                    cell_val = 0xff27dfde;

                } else if (u8 == costmap_2d_FREE_SPACE) {
                    cell_val = 0xffb9bebe;

                } else {
                    // uint8_t u8 = raw_u8;
                    // val = 0xffce2c3a;

                    double ratio = 1.0 * u8 / 253;
                    int r = (int)(ratio * 0xce);
                    int g = (int)(ratio * 0x2c);
                    int b = (int)(ratio * 0x3a);
                    cell_val = posix_mku32(posix_mku16(g, b), posix_mku16(r, 0xff));
                }
            } else if (NO_INFORMATION_val0 && u8 == costmap_2d_NO_INFORMATION) {
                cell_val = 0x0;

            } else {
                if (palette != nullptr && palette->count(u8) != 0) {
                    cell_val = palette->find(u8)->second;
                } else {
                    cell_val = posix_mku32(posix_mku16(u8, u8), posix_mku16(u8, 0xff));
                }
            }

            if (cell_size == 1) {
                // pos = margin_x + x + (margin_y + y) * pixel_pitch;
                pixels[pos] = cell_val;
                pos ++;

            } else {
                u8_data_fill_cell_val(margin_x, margin_y, x, y, pixel_pitch, cell_size, pixels, cell_val, false);
                pos += cell_size * cell_size;
            }
		}
    }
    pos += margin_x * cell_size; // last line's right margin
    pos += margin_y * pixel_pitch; // bottom margin
    VALIDATE(pos == pixel_pitch * size_y2, null_str);

    bool block_line = (block_line_color & 0xff000000) != 0;
    bool cell_line = (cell_line_color & 0xff000000) != 0;
    if (block_line || (cell_line && cell_size != 1)) {
        const int block_size = 10;
        if (cell_size == 1) {
            // if cell_size == 1, don't draw cell_line.
            VALIDATE(block_line, null_str);

            // x-remark, every 'block_size' cell
            for (int at = block_size; at < width; at += block_size) {
                pixels[margin_x + at] = block_line_color;
                pixels[margin_x + at + (size_y2 - 1) * pixel_pitch] = block_line_color;
            }

            // y-remark, every 'block_size' cell
            for (int at = height - 1; at >= 0; at -= block_size) {
                pixels[(margin_y + at) * pixel_pitch] = block_line_color;
                pixels[margin_x + width + (margin_y + at) * pixel_pitch] = block_line_color;
            }
        } else {
            // x-remark, every 'block_size' cell
            const int end_y = size_y2 - margin_y;
            // for (int at = block_size; at < width; at += block_size) {
            for (int at = 0; at < width; at ++) {
                int at2 = at * cell_size;
                for (int y = margin_y; y < end_y; y ++) {
                    int index = margin_x + at2 + y * pixel_pitch;
                    if (block_line && (at % block_size == 0)) {
                        pixels[index] = block_line_color;
                    } else if (cell_line) {
                        pixels[index] = cell_line_color;
                    }
                }
            }

            // y-remark, every 'block_size' cell
            const int end_x = pixel_pitch - margin_x;
            if (v_flip) {
                for (int at = height - 1 - block_size; at > 0; at -= block_size) {
                    // "+ cell_size - 1"? ---cell's first line from bottom to top.
                    int y_offset = (margin_y + at * cell_size + cell_size - 1) * pixel_pitch;
                    for (int x = margin_x; x < end_x; x ++) {
                        pixels[x + y_offset] = block_line_color;
                    }
                }

            } else {
                // for (int at = block_size; at < height; at += block_size) {
                for (int at = 0; at < height; at ++) {
                    int y_offset = (margin_y + at * cell_size) * pixel_pitch;
                    for (int x = margin_x; x < end_x; x ++) {
                        int index = x + y_offset;
                        if (block_line && (at % block_size == 0)) {
                            pixels[index] = block_line_color;
                        } else if (cell_line) {
                            pixels[index] = cell_line_color;
                        }
                    }
                }
            }
        }
    }

    return photo;
}

std::ostream& operator<<(std::ostream& s, const SDL_Rect& rect)
{
	s << rect.x << ',' << rect.y << " x "  << rect.w << ',' << rect.h;
	return s;
}

const tcharcdata_C rose_image_exts[] = {
	{"png", 3},	// 0: img_png
	{"jpg", 3}	// 1: img_jpg
};
const int nb_rose_image_exts = 2;

const std::string LOG_IMG_PREFIX = "img_";

std::string join_to_log_msg(int64_t ts, const std::string& devicename, const std::string& desc, const std::vector<timage_pair>& images)
{
	// std::string msg2 = "123<img>src=C:/ddksample/apps-res/app-kdesktop/images/misc/chat.png align=left box=no</img>\n456<img>src=misc/margin.png align=left box=no</img>\n789";

	std::stringstream ss;
	if (!devicename.empty()) {
		ss << "[" << devicename << "]";
	}
	ss << desc;
	char filename[256];
	int at = 0;
	const std::string logs_path = get_saves_logs_dir();
	for (std::vector<timage_pair>::const_iterator it = images.begin(); it < images.end(); ++ it, at ++) {
		const timage_pair& image = *it;
		// save it to local disk
		int format = image.image_format();
		VALIDATE(format >= 0 && format < nb_rose_image_exts, null_str);

		SDL_snprintf(filename, sizeof(filename), "%s/%s%s_%s_%i.%s", logs_path.c_str(),
			LOG_IMG_PREFIX.c_str(), devicename.c_str(), utils::format_time_ymdhms2(ts).c_str(), at, rose_image_exts[format].ptr);

		write_file(filename, (const char*)image.image.ptr, image.image.len);

		ss << "<img>src=" << filename << " align=left box=no</img>";
		if (!image.desc.empty()) {
			ss << "\n" << image.desc;

		} else if (at != (int)images.size() - 1) {
			ss << "\n";
		}
	}
	return ss.str();
}

void telem_array_C::resize_data(int desire_size, int _vsize)
{
	if (max_size == nposm) {
		if (elem_sz == 1) {
			desire_size = posix_align_ceil(desire_size, 4096);

		} else {
			desire_size = posix_align_ceil(desire_size, 256);
		}
	}
	VALIDATE(desire_size >= 0, null_str);
	if (_vsize != 0) {
		VALIDATE(_vsize <= vsize, null_str);
	}

	if (desire_size > size) {
		const int bytes = desire_size * elem_sz;
		uint8_t* tmp = (uint8_t*)malloc(bytes);
		memset(tmp, 0, bytes);
		if (data != nullptr) {
			if (_vsize != 0) {
				memcpy(tmp, data, _vsize * elem_sz);
			}
			free(data);
		}
		data = tmp;
		size = desire_size;
	}
}

uint8_t* telem_array_C::append_1()
{
	if (max_size != nposm) {
		VALIDATE(vsize < size, null_str);
	} else {
		resize_data(vsize + 1, vsize);
	}
	vsize += 1;
	return data + (vsize - 1) * elem_sz;
}

void telem_array_C::put_size(const void* _data, int _size)
{
	VALIDATE(_data != nullptr && _size > 0, null_str);
	if (max_size != nposm) {
		VALIDATE(vsize + _size <= size, null_str);
	} else {
		resize_data(vsize + _size, vsize);
	}
    memcpy(data + vsize * elem_sz, _data, _size * elem_sz);
    vsize += _size;
}

void telem_array_C::drop_first(int _size)
{
	VALIDATE(vsize >= _size, null_str);
	memcpy(data, data + _size * elem_sz, (vsize - _size) * elem_sz);
	vsize -= _size;
}

void telem_array_C::drop_at(int at)
{
	VALIDATE(at >= 0 && at < vsize, null_str);
	if (at < vsize - 1) {
		memcpy(data + at * elem_sz, data + (at + 1) * elem_sz, (vsize - at - 1) * elem_sz);
	}
	vsize --;
}

void telem_array_C::put_repeat_string(bool append, const std::string& str, int count)
{
	VALIDATE(append, null_str); // now only support append
    VALIDATE(!str.empty() && count > 0, null_str);
	VALIDATE(elem_sz == 1, null_str);

	int s = str.size();
	const char* c_str = str.c_str();

	resize_data(vsize + s * count, vsize);

    for (int at = 0; at < count; at ++) {
		memcpy(data + vsize, c_str, s);
        vsize += s;
    }
	VALIDATE(vsize == s * count, null_str);
}

void telem_array_C::assign_data(const telem_array_C& that)
{
	VALIDATE(that.elem_sz == elem_sz, null_str);

	resize_data(that.vsize, 0);
	if (that.vsize != 0) {
		memcpy(data, that.data, that.vsize * that.elem_sz);
	}
	vsize = that.vsize;
}

#ifdef telem_array_C_has_operator_equal
// In C++11 and later, noexcept must be added; this is important for vector optimizations.
telem_array_C& telem_array_C::operator=(telem_array_C&& that) noexcept
{
    if (this != &that) {
        // 1. Release your own old resources.
        if (data != nullptr) {
            free(data);
            data = nullptr;
        }

        // 2. Steal the other party's resources (without copying).
        data = that.data;
        size = that.size;
        vsize = that.vsize;
        // If 'max_size' and 'elem_sz are no longer const, assign them directly:
		// *const_cast<int*>(&max_size) = that.max_size;
		// *const_cast<int*>(&elem_sz) = that.elem_sz;
        max_size = that.max_size;
        elem_sz = that.elem_sz;

        // 3. Set the source object to a valid empty state (required!).
        that.data = nullptr;
        that.size = 0;
        that.vsize = 0;
    }
    return *this;
}
#endif

namespace zlib {
int compress(const uint8_t* uncompress_data, int uncompress_len, telem_array_C& compress_str, int level)
{
	VALIDATE(level == Z_DEFAULT_COMPRESSION || (level >= Z_BEST_SPEED && level <= Z_BEST_COMPRESSION), null_str);
	// Z_DEFAULT_COMPRESSION   => 6
    // Initialize zlib decompression stream
    z_stream zs = {};
    if (deflateInit(&zs, Z_DEFAULT_COMPRESSION) != Z_OK) {
        return nposm;
    }
    
    // Get the absolute safe upper limit on size
    size_t max_size = deflateBound(&zs, uncompress_len);
    
    // compress_str.clear();
    compress_str.resize_data(compress_str.vsize + max_size, compress_str.vsize);
    // Set input data (compressed data)
    zs.avail_in = uncompress_len;
    zs.next_in = const_cast<uint8_t*>(uncompress_data);
    zs.avail_out = compress_str.size - compress_str.vsize;
    zs.next_out = compress_str.data + compress_str.vsize;
    
    // Perform compression
    int ret = deflate(&zs, Z_FINISH);
    bool success = (ret == Z_STREAM_END);
    
    if (success) {
        compress_str.vsize += zs.total_out;
    }
    
	int result = zs.total_out;
    // clear
    deflateEnd(&zs);
    return success? result: nposm;
}

// Decompression function: Decompress the compressed string back to the original string
int uncompress(const uint8_t* compress_data, int compress_len, telem_array_C& uncompress_str)
{
    // Initialize zlib decompression stream
    z_stream zs;
    zs.zalloc = Z_NULL;
    zs.zfree = Z_NULL;
    zs.opaque = Z_NULL;
    
    if (inflateInit(&zs) != Z_OK) {
        return nposm;
    }
    
    // Set input data (compressed data)
    zs.avail_in = compress_len;
    zs.next_in = const_cast<uint8_t*>(compress_data);
    
    // Decompression buffer size (usually decompressed data is larger than compressed data; 
    // here, initially guess 4 times the input size)
    const size_t CHUNK_SIZE = 1024 * 256; // 256KB
/*
    size_t output_size = compress_len * 4; // Initial guess
    if (output_size < CHUNK_SIZE) {
        output_size = CHUNK_SIZE;
    }
*/    
    // uncompress_str.clear();
	const int original_vsize = uncompress_str.vsize;
    
    int ret;
    do {
        // Expand output buffer
        uncompress_str.resize_data(uncompress_str.vsize + CHUNK_SIZE, uncompress_str.vsize);
        zs.avail_out = uncompress_str.size - uncompress_str.vsize;
        zs.next_out = reinterpret_cast<Bytef*>(uncompress_str.data + uncompress_str.vsize);
        
        ret = inflate(&zs, Z_NO_FLUSH);
        
        if (ret != Z_OK && ret != Z_STREAM_END) {
			uncompress_str.vsize = original_vsize;
            inflateEnd(&zs);
            return nposm;
        }
        // Remember the actual size of the decompressed data so far
        uncompress_str.vsize = original_vsize + zs.total_out;
    } while (ret != Z_STREAM_END);
    
	int result = zs.total_out;
    // clear
    inflateEnd(&zs);
    return result;
}

void test(const uint8_t* data, int size)
{   
    VALIDATE(data != nullptr, null_str);
    VALIDATE(size > 0, null_str);

    SDL_Log("Original size: %i bytes", size);
    // SDL_Log("Original: %s", (char*)original.data);
    
    // compress
    telem_array_C compressed(sizeof(uint8_t));
	compressed.put_size(data, size);
	int before_vsize = compressed.vsize;
    if (compress(data, size, compressed) != nposm) {
		// 1045438
		// VALIDATE(compressed.vsize == before_vsize + 1045438, null_str);
        SDL_Log("Compressed size: %i bytes", (int)compressed.vsize - before_vsize);
        SDL_Log("Compression ratio: %.2f%%", (double)(compressed.vsize - before_vsize) / size * 100);
        
        // uncompress
        telem_array_C decompressed(sizeof(uint8_t));
		decompressed.put_size(data, size);
		decompressed.put_size(data, size);
		int before_vsize2 = decompressed.vsize;
        if (uncompress(compressed.data + before_vsize, compressed.vsize - before_vsize, decompressed) != nposm) {
			VALIDATE(decompressed.vsize - before_vsize2 == size, null_str);
            SDL_Log("Decompressed size: %i bytes", (int)decompressed.vsize - before_vsize2);
            // SDL_Log("Decompressed: %s", decompressed.data);
            
            // Verification
            if (size == decompressed.vsize - before_vsize2 && memcmp(data, decompressed.data + before_vsize2, size) == 0) {
                SDL_Log("Success: Original and decompressed strings match!");
            } else {
                SDL_Log("Error: Strings do not match!");
            }
        } else {
            SDL_Log("Failed to decompress!");
        }
    } else {
        SDL_Log("Failed to compress!");
    }
}

void test_compression_levels(const uint8_t* data, int size)
{   
	VALIDATE(data != nullptr && size > 0, null_str);
    SDL_Log("Original size: %i bytes\n", size);
    
    // Test different levels
	telem_array_C decompressed(sizeof(uint8_t));
    for (int level = 1; level <= 10; level++) {
        z_stream zs = {};
		if (level <= 9) {
			deflateInit(&zs, level);
		} else {
			SDL_Log("Use the highest compression level and maximum memory");
			// windowBits: 15 (最大32KB窗口)
			// memLevel: 9 (最大内存，256KB)
			// 策略: Z_DEFAULT_STRATEGY
			deflateInit2(&zs, 
                          Z_BEST_COMPRESSION,  // 9级压缩
                          Z_DEFLATED,          // 压缩方法
                          15,                  // windowBits
                          9,                   // memLevel (最大内存)
                          Z_DEFAULT_STRATEGY); // 压缩策略
		}
        
        zs.avail_in = size;
        zs.next_in = (Bytef*)data;
        
        std::string compressed;
        compressed.resize(size);
        zs.avail_out = compressed.size();
        zs.next_out = (Bytef*)&compressed[0];
        
        uint32_t start = SDL_GetTicks();
        deflate(&zs, Z_FINISH);
        uint32_t end = SDL_GetTicks();
        
        compressed.resize(zs.total_out);
        deflateEnd(&zs);
        
        uint32_t duration = end - start;
        SDL_Log("Level %i : %i bytes (%.2f%%) time: %i ms", 
            level, (int)compressed.size(), (double)compressed.size() / size * 100,
            (int)duration);

		decompressed.clear();
		int result = uncompress((const uint8_t*)compressed.data(), compressed.size(), decompressed);
		VALIDATE(result == size && result == decompressed.vsize, null_str);
		VALIDATE(memcmp(decompressed.data, data, size) == 0, null_str);
    }
}

}

namespace image {

fget_image rose_get_image;

}

namespace sound {

fplay_sound rose_play_sound;

void rose_play_sound_simple(const std::string& files)
{
	rose_play_sound(files, SOUND_FX, 0);
}

}
