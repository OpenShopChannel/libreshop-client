/*-----------------------------------------------------------------------

    dl.h - HTTP Download library using cURL
	
    Copyright (C) 2026 Abdelali221

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <https://www.gnu.org/licenses/>.

-----------------------------------------------------------------------*/

#ifndef _DL_H_
#define _DL_H_
#include <curl/curl.h>

typedef struct response {
	char* str;
	uint32_t sz;
} response;

typedef struct response_fd {
	FILE* fd;
	uint32_t sz;
} response_fd;

int dl_init();
void dl_deinit();
void dl_set_file_chunk_cb(void (*cb)(void* data));
int dl_download_from_url_to_mem(const char* url, response* data);
int dl_download_from_url_to_file(const char* url, response_fd* data);
int dl_get_size_from_url(const char* url, size_t* dest);

#endif