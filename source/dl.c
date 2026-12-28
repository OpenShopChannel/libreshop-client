/*-----------------------------------------------------------------------

    dl.c - HTTP Download library using cURL
	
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

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>

#include "config.h"
#include "dl.h"

#include <curl/curl.h>

CURL *curl;

void (*chunk_callback)(void* data) = NULL;


size_t write_chunk_to_mem(void* data, size_t size, size_t nmemb, void* usrdata) {
	response* ptr = (response*)usrdata;

	char* new_block = calloc(ptr->sz + nmemb, 1);
	if(!new_block) {
		printf("\nFailed to realloc!! | nmemb = %d , ptr->sz = 0x%x", nmemb, ptr->sz);
		return 0;
	}

	memcpy(new_block, ptr->str, ptr->sz);
	free(ptr->str);
	memcpy(&new_block[ptr->sz], data, nmemb);

	ptr->sz += nmemb;
	ptr->str = new_block;

	return nmemb;
}

size_t write_chunk_to_file(void* data, size_t size, size_t nmemb, void* usrdata) {
	response_fd* ptr = (response_fd*)usrdata;
	if(!ptr->fd) return 0;

	fwrite(data, nmemb, 1, ptr->fd);
	ptr->sz += nmemb;

	if(chunk_callback) {
		chunk_callback(usrdata);
	}

	return nmemb;
}

int dl_init() {
    int ret = 0;

	curl = curl_easy_init();
	if(!curl) {
		ret = -1;
		goto exit;
	}

	curl_easy_setopt(curl, CURLOPT_USERAGENT, "LibreShop/" VERSION);

	curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
	curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
exit:
    return ret;
}

void dl_set_file_chunk_cb(void (*cb)(void* data)) {
	chunk_callback = cb;
}

void dl_deinit() {
	curl_easy_cleanup(curl);
}

int dl_download_from_url_to_mem(const char* url, response* data) {
	data->str = calloc(1, 1);
	data->sz = 0;
	curl_easy_setopt(curl, CURLOPT_NOBODY, 0L);
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_chunk_to_mem);
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void*)data);
	curl_easy_setopt(curl, CURLOPT_URL, url);
	CURLcode ret = curl_easy_perform(curl);
	
	return ret;
}

int dl_download_from_url_to_file(const char* url, response_fd* data) {
	data->sz = 0;
	curl_easy_setopt(curl, CURLOPT_NOBODY, 0L);
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_chunk_to_file);
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void*)data);
	curl_easy_setopt(curl, CURLOPT_URL, url);
	CURLcode ret = curl_easy_perform(curl);
	
	return ret;
}

int dl_get_size_from_url(const char* url, size_t* dest) {
	curl_easy_setopt(curl, CURLOPT_URL, url);
	curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
	curl_easy_setopt(curl, CURLOPT_NOBODY, 1L);
	int ret = curl_easy_perform(curl);
	if(ret == CURLE_OK) {
		curl_off_t size = 0;
		ret = curl_easy_getinfo(curl, CURLINFO_CONTENT_LENGTH_DOWNLOAD_T, &size);
		*dest = size;
		if (ret != CURLE_OK || *dest < 0) return ret;
	}
	return ret;
}
