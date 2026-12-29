#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <stdbool.h>
#include <wiiuse/wpad.h>
#include <time.h>
#include <math.h>
#include <unistd.h>
#include "pngu.h"

#include "dl.h"

#define INTLEN(x) ({int r = 1; int v = x; while(v > 9) { r++; v /= 10; }; r;})

#define RIGHT_MIDDLE_LINK 185
#define VER_BAR 186
#define RIGHT_TOP_CORNER 187
#define RIGHT_BOTTOM_CORNER 188
#define LEFT_BOTTOM_CORNER 200
#define LEFT_TOP_CORNER 201
#define BOTTOM_MIDDLE_LINK 202
#define TOP_MIDDLE_LINK 203
#define LEFT_MIDDLE_LINK 204
#define HOR_BAR 205
#define CENTER_PLUS_LINK 206

#define AI_FLAG "AI_ASSISTED"
#define NAND_FLAG "WRITES_TO_NAND"

#define ICONS_ZIP_URL "https://hbb1.oscwii.org/hbb/homebrew_browser/temp_files.zip"

// needed for MIN
#include <sys/param.h>

#include <jansson.h>
#include <zip.h>

#include "debug.h"
#include "config.h"
#include "main.h"

#include "acknowledgements_json.h"

int CON_ROWS = 0, CON_COLS = 0;

void clear_screen() {
    printf("\x1b[2J");
}

void POSCursor(uint8_t X, uint8_t Y) {
	printf("\x1b[%d;%dH", Y, X);
}

void print_topbar(char* text) {
    POSCursor(1, 1);
    printf(" %s",  text);
    POSCursor(CON_COLS - (strlen(VERSION) + strlen("LibreShop v")) - 1, 0);
    printf("LibreShop v" VERSION);
    POSCursor(1, 2);
    for(int i = 0; i < CON_COLS; i++) putchar('=');
}

int process_inputs(int limit, int* offset, int* index, int noscroll) {
    int canDisplayAmount = MIN(CON_ROWS - 4, limit - *(int*)offset);
    int maxOffset = MAX(0, limit - canDisplayAmount);
    int endOfIndex = *(int*)offset + canDisplayAmount;

    int ret = 0;
    while(true) {

        VIDEO_WaitVSync();
        VIDEO_WaitVSync();
        VIDEO_WaitVSync();
        PAD_ScanPads();        
        WPAD_ScanPads();
        
        u32 pressed = WPAD_ButtonsDown(0);
        u16 gcpressed = PAD_ButtonsDown(0);

        if ( ((pressed & WPAD_BUTTON_DOWN) || (gcpressed & PAD_BUTTON_DOWN)) || (noscroll && ((pressed & WPAD_BUTTON_RIGHT) || (gcpressed & PAD_BUTTON_RIGHT)))) {
            (*index)++;
            if (noscroll) (*index) = endOfIndex;
            if (*(int*)index >= endOfIndex) {
                (*offset)++;
                if (*(int*)offset > maxOffset) (*offset)--;
            }
            if (*(int*)index >= limit) (*index)--;
            ret = 4;
            break;
        }
        else if (((pressed & WPAD_BUTTON_UP) || (gcpressed & PAD_BUTTON_UP)) || (noscroll && ((pressed & WPAD_BUTTON_LEFT) || (gcpressed & PAD_BUTTON_LEFT)))) {
            (*index)--;
            if (noscroll) (*index) = *(int*)offset - 1;
            if (*(int*)index < *(int*)offset) {
                (*offset)--;
                if (*(int*)offset < 0) (*offset)++;
            }
            if (*(int*)index < 0) (*index)++;
            ret = 5;
            break;
        }
        else if (!noscroll && ((pressed & WPAD_BUTTON_LEFT) || (gcpressed & PAD_BUTTON_LEFT))) {
            (*index) -= canDisplayAmount;
            (*offset) -= canDisplayAmount;
            if (*(int*)index < 0) (*index) = 0;
            if (*(int*)offset < 0) (*offset) = 0;
            break;
        }
        else if (!noscroll && ((pressed & WPAD_BUTTON_RIGHT) || (gcpressed & PAD_BUTTON_RIGHT))) {
            (*index) += canDisplayAmount;
            (*offset) += canDisplayAmount;
            if (*(int*)index >= limit) (*index) = limit - 1;
            if (*(int*)offset > maxOffset) (*offset) = maxOffset;
            break;
        }
        else if ((pressed & WPAD_BUTTON_HOME) || (gcpressed & PAD_BUTTON_START)) {
            ret = -1;
            break;
        }
        else if (((pressed & WPAD_BUTTON_A) || (gcpressed & PAD_BUTTON_A))) {
            ret = 1;
            break;
        }
        else if ((pressed & WPAD_BUTTON_B) || (gcpressed & PAD_BUTTON_B)) {
            ret = 2;
            break;
        }
        else if ((pressed & WPAD_BUTTON_1) || (gcpressed & PAD_BUTTON_X)) {
            ret = 3;
            break;
        }
    }

    return ret;
}

void print_cursor(int currentfile, int cursor) {
    POSCursor(1, currentfile + 3);
    if (currentfile == cursor) {
        putchar('>');
    } else {
        putchar(' ');
    }

}

void print_bottombar(int limit, int offset, char* bottom, int printable) {
    POSCursor(1, CON_ROWS);
    printf(CLEAR_LINE);
    if(limit > 0) printf(" Showing %d-%d of %d", offset + 1, printable ? offset + printable : MIN(limit, offset + CON_ROWS - 5), limit);
    POSCursor(CON_COLS - strlen(bottom) - 1, CON_ROWS);
    printf(bottom);
    POSCursor(1, CON_ROWS - 1);
    for(int i = 0; i < CON_COLS; i++) putchar('=');
}

void TUI_DrawBox(uint8_t start_X, uint8_t start_Y, uint8_t size_X, uint8_t size_Y) {
    int X, Y;
    CON_GetMetrics(&X, &Y);
    for(int i = start_Y; i < start_Y + size_Y; i++) {
        if(i == start_Y) {
            for(int j = start_X; j < start_X + size_X; j++) {
                if(j == start_X) {
                    POSCursor(j , i);
                    putchar(LEFT_TOP_CORNER);
                } else if (j == start_X + size_X - 1) {
                    POSCursor(j , i);
                    putchar(RIGHT_TOP_CORNER);
                } else {
                    POSCursor(j , i);
                    putchar(HOR_BAR);
                }
            }
        } else if (i == start_Y + size_Y - 1) {
            for(int j = start_X; j < start_X + size_X; j++) {
                if(j == start_X) {
                    POSCursor(j , i);
                    putchar(LEFT_BOTTOM_CORNER);
                } else if (j == start_X + size_X - 1) {
                    POSCursor(j , i);
                    putchar(RIGHT_BOTTOM_CORNER);
                } else {
                    POSCursor(j , i);
                    putchar(HOR_BAR);
                }
            }
        } else {
            POSCursor(start_X , i);
            putchar(VER_BAR);
            POSCursor(start_X + size_X-1 , i);
            putchar(VER_BAR);
        }
    }
}

void progress_bar(int percent, int line) {
    TUI_DrawBox(1, line, CON_COLS, 3);
    char bar[CON_COLS - 2 + 1];
    for (int i = 0; i < CON_COLS - 2; i++) {
        if (i < (percent * CON_COLS - 2) / 100) bar[i] = '#';
        else bar[i] = ' ';
    }
    bar[CON_COLS - 2] = '\0';
    POSCursor(2, line + 1);
    printf("%s", bar);
    POSCursor(CON_COLS - 7, line + 3);
    printf("%d%%   ", percent);
}

float total_bar = 0;

void download_bar(void* data) {
    response_fd* res = data;
    float percent = (res->sz / total_bar) * 100;
    progress_bar(percent, 10);
}

void download_app(const char* appname, const char* _hostname, json_t* app) {
    json_t* archive = json_object_get(json_object_get(app, "assets"), "archive");

    char* title = malloc(12 + strlen(appname) + 1);
    sprintf(title, "Downloading %s", appname);
    char* hostname = strdup(_hostname);

    clear_screen();
    print_topbar(title);

    print_bottombar(0, 0, "Please wait until the bars finish.", 1);

    FILE* fp = fopen(APPS_DIR "/temp.zip", "wb+");
    if(!fp) {
        printf("\nError opening file!\n");
        sleep(3);
    }
    response_fd data;
    data.fd = fp;

    POSCursor(1, 13);
    printf(PGLB);

    progress_bar(0, 10);

    char* zip_url = strdup(json_string_value(json_object_get(archive, "url")));
    total_bar = json_integer_value(json_object_get(archive, "size"));
    dl_set_file_chunk_cb(download_bar);
    dl_download_from_url_to_file(zip_url, &data);
    dl_set_file_chunk_cb(NULL);
    fseek(fp, 0, SEEK_SET);

    POSCursor(1, 13);
    printf(PGEX);

    zip_error_t error;
    zip_t* zip = zip_open_from_source(zip_source_filep_create(fp, 0, data.sz, &error), 0, &error);

    zip_file_t* file;
    zip_stat_t stat;
    int entryamount = zip_get_num_entries(zip, 0);
    int percent = 0;
    for (int i = 0; i < entryamount; i++) {
        zip_stat_index(zip, i, 0, &stat);

        int slashes = 0;
        for (int j = 0; stat.name[j] != '\0'; j++) {
            if (stat.name[j] == '/') slashes++;
        }

        char* name = strdup(stat.name);
        name[0] = '/';

        int slashes2 = 0;
        DIR* check;
        for (int j = 0; stat.name[j] != '\0'; j++) {
            if (stat.name[j] == '/') {
                slashes2++;
                if (slashes == slashes2) {
                    for (int k = 0; k <= j; k++) {
                        name[k + 1] = stat.name[k];
                        if (stat.name[k] == '/') {
                            name[k + 1] = '\0';
                            
                            check = opendir(name);
                            if (!check) {
                                if (mkdir(name, 0600) != 0) {
                                    printf("\ncreating directory %s failed - HOME (Start) to exit\n", name);
                                    home_exit(true);
                                }
                            }
                            else closedir(check);
                            
                            name[k + 1] = '/';
                        }
                    }
                }
            }
        }

        free(name);

        char* filename = malloc(strlen(stat.name) + 2);
        sprintf(filename, "/%s", stat.name);

        POSCursor(1, 18);
        printf("  (%d/%d) Extracting file %s", i + 1, entryamount, filename);
        int con_x, con_y;
        CON_GetPosition(&con_x, &con_y);
        printf("%*s", CON_COLS - 7 - con_x, "");

        FILE* fp = fopen(filename, "wb");
        if (fp == NULL) {
            printf("\nCannot open %s.\n", filename);
            home_exit(true);
        }

        int bufsize = 1024;
        char buf[bufsize];
        
        int current = 0;
        float total = stat.size;
        int received = 0;
        
        file = zip_fopen_index(zip, i, 0);
        while ((received = zip_fread(file, buf, bufsize)) > 0) {
            current += received;

            int percent = (current / total) * 100;
            progress_bar(percent, 15);
            fwrite(buf, received, 1, fp);
        }
        zip_fclose(file);
        fclose(fp);
        float index1 = i + 1;
        percent = (index1 / entryamount) * 100;
        progress_bar(percent, 10);

        free(filename);
    }
    fclose(fp);
    zip_close(zip);
    remove(APPS_DIR "/temp.zip");
    POSCursor(1, 13);
    printf("  (3/3) Installation complete.");
    print_bottombar(-1, 0, "Press any button to continue.", 0);

    while(true) {
        VIDEO_WaitVSync();
        PAD_ScanPads();  
        WPAD_ScanPads();
        if (WPAD_ButtonsDown(0) || PAD_ButtonsDown(0)) break;
    }

    free(title);
    free(hostname);
}

s32 draw_icon(void* png_ptr) {
	IMGCTX ctx = NULL;
	PNGUPROP imgProp;

	s32 ret;

	ctx = PNGU_SelectImageFromBuffer(png_ptr);
	if (!ctx) {
		ret = -1;
		goto out;
	}

	ret = PNGU_GetImageProperties(ctx, &imgProp);
	if (ret != PNGU_OK) {
		ret = -1;
		goto out;
	}

	PNGU_DECODE_TO_COORDS_YCbYCr(ctx, 550-imgProp.imgWidth,140-imgProp.imgHeight, imgProp.imgWidth, imgProp.imgHeight, 640, 576, VIDEO_GetNextFramebuffer());

	ret = 0;

out:
	if (ctx) {
		PNGU_ReleaseImageContext(ctx);
	}

	return ret;
}

int get_next_word_len(const char* str, int strlen) {
    int pos = 0;
    for(; pos < strlen; pos++) {
        if(str[pos] == '\n' || str[pos] == ' ') {
            return pos;
        }
    }
    return pos;
}

int get_number_of_lines(const char* str, int strlen) {
    int lines = 0;
    int x_pos = 0;
    for(int pos = 0; pos < strlen; pos++) {
        if(str[pos] == ' ' && str[pos + 1] != ' ') {
            if(x_pos + get_next_word_len(&str[pos + 1], strlen - pos - 1) > CON_COLS) {
                x_pos = 0;
                lines++;
            }
        } else if(str[pos] == '\n') {
            x_pos = 0;
            lines++;
        } else {
            x_pos++;
        }
    }
    return lines;
}

void app_info(json_t* config, const char* hostname, json_t* app) {
    char* name = strdup(json_string_value(json_object_get(app, "name")));
    const char* version = json_string_value(json_object_get(app, "version"));
    const char* authors = json_string_value(json_object_get(app, "author"));
    int downloads = json_integer_value(json_object_get(app, "downloads"));
    time_t release_ts = json_integer_value(json_object_get(app, "release_date"));
    float app_size = json_integer_value(json_object_get(app, "uncompressed_size"));
    json_t* flags = json_object_get(app, "flags");

    const char* description = json_string_value(json_object_get(json_object_get(app, "description"), "long"));
    const char* description_short = json_string_value(json_object_get(json_object_get(app, "description"), "short"));
    int desclen = strlen(description);

    int n_flags = json_array_size(flags);

    char size_str[10] = {0};
    if(app_size < 1000000) {
        sprintf(size_str,"%.1f KB", (float)(app_size / 1000));
    } else if(app_size < 2000000) {
        sprintf(size_str,"%d KB", (int)(app_size / 1000));
    } else {
        sprintf(size_str,"%.2f MB", (float)(app_size / 1000000));
    }

    char timestring[12];
    strftime(timestring, 12, "%d %b %Y", gmtime(&release_ts));

    int pos = 0;
    int lines = get_number_of_lines(description, desclen);

    char* formatted = calloc(strlen(description) + lines + 1, 1);
    int x_pos = 0;
    for(; pos < desclen; pos++) {
        if(description[pos] == ' ') {
            if(x_pos + get_next_word_len(&description[pos + 1], desclen - pos - 1) >= CON_COLS) {
                x_pos = 0;
                formatted[pos] = '\n';
            } else {
                x_pos++;
                formatted[pos] = description[pos];
            }
        } else if(description[pos] == '\n') {
            x_pos = 0;
            formatted[pos] = '\n';
        } else if(description[pos] == '\t') {
            formatted[pos] = ' ';
        } else {
            formatted[pos] = description[pos];
            x_pos++;
        }
    }
    int formatted_len = strlen(formatted);
    lines = get_number_of_lines(formatted, formatted_len);

    int start_line = 0;
    
show_info:
    int description_offset = 8;
    clear_screen();
    print_topbar(name);

    printf("\n  App name: %s\n", name);
    printf("  App version: %s\n", version);
    printf("  Created by %s\n", authors);
    printf("  Download count : %d\n", downloads);
    printf("  App size : %s\n", size_str);

    if(flags) {
        if(n_flags) {
            putchar('\n');
            for(int i = 0; i < n_flags; i++) {
                if(!strcmp(AI_FLAG, json_string_value((json_array_get(flags, i))))) {
                printf("  This app has been made with AI assistance\n");
                description_offset++;
                } else if(!strcmp(NAND_FLAG, json_string_value((json_array_get(flags, i))))) {
                printf("  This app writes to the NAND\n");
                description_offset++;
                }
            }
        }
    }
    
    printf("  Released on %s", timestring);
    printf("\n\nShort description :\n\n");
    printf(description_short);
    if(lines) printf("\n\nlong description :");
    description_offset += 7;

    uint8_t* icon_buff = NULL;
    char* icon_path = calloc(12 + strlen(json_string_value(json_object_get(app, "slug"))) + strlen(APPS_DIR) + 4 + 1, 1);
    sprintf(icon_path,APPS_DIR "/apps_icons/%s.png", json_string_value(json_object_get(app, "slug")));
    FILE* fp = fopen(icon_path, "rb");
    struct stat st;
    if(fp) {
        fstat(fileno(fp), &st);
        long f_size = st.st_size;
        icon_buff = malloc(f_size);
        fread(icon_buff, 1, f_size, fp);
        fclose(fp);
    } else {
        printf(" Failed! Cannot open file");
        sleep(1);
    }

    if(icon_buff) draw_icon(icon_buff);
    
    int printable = MIN(CON_ROWS - 3 - description_offset, lines);
    
    while(true) {
        int start_pos = 0;
        for(int i = 0; i < start_line; i++) {
            for(; start_pos < desclen; start_pos++) {
                if(formatted[start_pos] == '\n') {
                    start_pos++;
                    break;
                }
            }
        }
        int j = 0;
        char* on_screen_desc = &formatted[start_pos];
        for(int i = 0; i < printable; i++) {
            POSCursor(1, description_offset + 1 + i);
            printf(CLEAR_LINE);
            for(; on_screen_desc[j] != '\n' && j < formatted_len; j++) {
                putchar(on_screen_desc[j]);
            }
            j++;
        }
        print_bottombar(lines, start_line, "A to download, B for back, HOME (Start) to exit", printable);
        while(1) {
            VIDEO_WaitVSync();
            WPAD_ScanPads();
            uint16_t pressed = WPAD_ButtonsDown(0);

            if(pressed & WPAD_BUTTON_DOWN && start_line < lines - printable) {
                start_line++;
                break;
            } else if(pressed & WPAD_BUTTON_UP && start_line > 0) {
                start_line--;
                break;
            } else if(pressed & WPAD_BUTTON_A) {
                download_app(name, hostname, app);
                goto show_info;
            } else if(pressed & WPAD_BUTTON_B) {
                goto go_back;
            } else if(pressed & WPAD_BUTTON_HOME) {
                clear_screen();
                printf("Exiting...");
                exit(0);
            }
        }
    }
go_back:
    if(icon_buff) free(icon_buff);
    free(name);
    free(formatted);
}

void surf_category(json_t* config, const char* hostname, const char* name, json_t* category) {
    const char* categoryname = json_string_value(json_object_get(category, "display_name"));
    const char* catslug = json_string_value(json_object_get(category, "name"));

    json_t* repos = json_object_get(config, "repos");
    json_t* repo = json_object_get(repos, hostname);
    json_t* contents = json_object_get(repo, "contents");

    json_t* apps = json_object_get(contents, catslug);
    int appsamount = json_array_size(apps);
    
    char* title = malloc(8 + strlen(name) + 3 + strlen(categoryname) + 1);
    sprintf(title, "Surfing %s > %s", name, categoryname);

    int index = 0;
    int offset = 0;
    int i;
    while(true) {
        clear_screen();
        print_topbar(title);

        int printable = MIN(CON_ROWS - 4, appsamount);
        for (i = offset; i < (offset + printable); i++) {
            json_t* app = json_array_get(apps, i);
            
            print_cursor(i - offset, index - offset);
            POSCursor(3, 3 + i - offset);
            printf("%s", json_string_value(json_object_get(app, "name")));
        }

        print_bottombar(appsamount, offset, "A to engage, B for back, HOME (Start) to exit", 0);
        int ret = process_inputs(appsamount, &offset, &index, 0);
        if (ret == 2) break;
        else if (ret == -1) {
            clear_screen();
            printf("Exiting...\n");
            exit(0);
        }
        else if (ret == 1) {
            app_info(config, hostname, json_array_get(apps, index));
        }
    }

    free(title);
}
void download_icons(const char* hostname, size_t zip_size) {
    char* title = malloc(12 + 5 + 1);
    sprintf(title, "Downloading icons");

    clear_screen();
    print_topbar(title);

    print_bottombar(0, 0, "Please wait until the download finish.", 1);

    FILE* fp = fopen(APPS_DIR "/icons.zip", "wb+");
    if(!fp) {
        printf("\nError opening file!\n");
        sleep(3);
    }
    response_fd data;
    data.fd = fp;

    total_bar = zip_size;
    dl_set_file_chunk_cb(download_bar);
    dl_download_from_url_to_file(ICONS_ZIP_URL, &data);
    dl_set_file_chunk_cb(NULL);
    fseek(fp, 0, SEEK_SET);

    zip_error_t error;
    zip_t* zip = zip_open_from_source(zip_source_filep_create(fp, 0, data.sz, &error), 0, &error);

    zip_file_t* file;
    zip_stat_t stat;
    int entryamount = zip_get_num_entries(zip, 0);
    int percent = 0;
    for (int i = 0; i < entryamount; i++) {
        zip_stat_index(zip, i, 0, &stat);

        int slashes = 0;
        for (int j = 0; stat.name[j] != '\0'; j++) {
            if (stat.name[j] == '/') slashes++;
        }

        char* name = strdup(stat.name);
        name[0] = '/';

        int slashes2 = 0;
        DIR* check;
        check = opendir(APPS_DIR "/apps_icons/");
        if (!check) {
            if (mkdir(APPS_DIR "/apps_icons/", 0600) != 0) {
                printf("\ncreating directory %s failed - HOME (Start) to exit\n", name);
                home_exit(true);
            }
        }
        closedir(check);
        for (int j = 0; stat.name[j] != '\0'; j++) {
            if (stat.name[j] == '/') {
                slashes2++;
                if (slashes == slashes2) {
                    for (int k = 0; k <= j; k++) {
                        name[k + 1] = stat.name[k];
                        if (stat.name[k] == '/') {
                            name[k + 1] = '\0';
                            
                            check = opendir(name);
                            if (!check) {
                                if (mkdir(name, 0600) != 0) {
                                    printf("\ncreating directory %s failed - HOME (Start) to exit\n", name);
                                    home_exit(true);
                                }
                            }
                            else closedir(check);
                            
                            name[k + 1] = '/';
                        }
                    }
                }
            }
        }

        free(name);

        char* filename = malloc(strlen(stat.name) + strlen(APPS_DIR) + 12 + 2);
        sprintf(filename, "%s/apps_icons/%s", APPS_DIR, stat.name);

        POSCursor(1, 18);
        printf("  (%d/%d) Extracting file %s", i + 1, entryamount, &filename[strlen("/apps/libreshop/apps_icon")]);
        
        FILE* fp = fopen(filename, "wb");
        if (fp == NULL) {
            printf("\nCannot open %s.\n", filename);
            home_exit(true);
        }

        int bufsize = 1024;
        char buf[bufsize];
        
        int current = 0;
        float total = stat.size;
        int received = 0;
        
        file = zip_fopen_index(zip, i, 0);
        while ((received = zip_fread(file, buf, bufsize)) > 0) {
            current += received;

            int percent = (current / total) * 100;
            progress_bar(percent, 10);
            fwrite(buf, received, 1, fp);
        }
        zip_fclose(file);
        fclose(fp);

        float index1 = i + 1;
        percent = (index1 / entryamount) * 100;
        progress_bar(percent, 15);

        free(filename);
    }
    
    zip_close(zip);
    fclose(fp);
    remove(APPS_DIR "/icons.zip");
    POSCursor(1, 13);
    printf("  (3/3) Installation complete.");
    print_bottombar(-1, 0, "", 0);
    sleep(1);
    free(title);
}

void surf_repository(json_t* config, const char* hostname) {
    json_t* repos = json_object_get(config, "repos");
    json_t* repo = json_object_get(repos, hostname);
    json_t* information = json_object_get(repo, "information");

    json_t* categories = json_object_get(information, "available_categories");
    int arraysize = json_array_size(categories);

    const char* name = json_string_value(json_object_get(information, "name"));
    size_t zip_size = 0;
    dl_get_size_from_url(ICONS_ZIP_URL, &zip_size);
    if(json_is_true(json_object_get(config, "download_icons_dialog"))
        && zip_size != (size_t)json_integer_value(json_object_get(config, "icons_zip_size")))
    {
        download_icons(hostname, zip_size);
        json_object_set(config, "icons_zip_size", json_integer(zip_size));
        FILE* _config = fopen(APPS_DIR "/config.json", "w");
        json_dumpf(config, _config, JSON_INDENT(2));
        fclose(_config);
    }
    char* title = malloc(strlen(name) + 1 + 8);
    sprintf(title, "Surfing %s", name);

    int index = 0;
    int offset = 0;
    while(true) {
        clear_screen();
        print_topbar(title);

        int processed = MIN(CON_ROWS - 3, arraysize);
        for (int i = offset; i < (offset + processed); i++) {
            json_t* category = json_array_get(categories, i);

            print_cursor(i - offset, index - offset);
            POSCursor(3, 3 + i);
            printf("%s", json_string_value(json_object_get(category, "display_name")));
        }

        print_bottombar(arraysize, offset, "A to engage, B for back, HOME (Start) to exit", 0);
        int ret = process_inputs(arraysize, &offset, &index, 0);
        if (ret == 2) break;
        else if (ret == -1) {
            clear_screen();
            printf("Exiting...\n");
            exit(0);
        }
        else if (ret == 1) {
            surf_category(config, hostname, name, json_array_get(categories, index));
        }
    }
    free(title);
}

void open_settings() {
    int index = 0;
    int offset = 0;

    int lines = acknowledgements_json_size / 77;
    char buf[78];
    buf[77] = '\0';

    while(true) {
        clear_screen();
        print_topbar("Settings");

        int printable = MIN(CON_ROWS - 4, lines);
        for (int k = offset; k < (offset + printable); k++) {
            for (int l = 0; l < 77; l++) {
                buf[l] = acknowledgements_json[l + (k * 77)];
            }
            printf("%s", buf);
        }

        print_bottombar(lines, offset, "B for back, HOME (Start) to exit", 0);

        int ret = process_inputs(lines, &offset, &index, 1);
        if (ret == 2) break;
        else if (ret == -1) {
            clear_screen();
            printf("Exiting...\n");
            exit(0);
        }
    }
}

void start_tui(json_t* config) {
    json_t* repositories = json_object_get(config, "repositories");
    int reposamount = json_array_size(repositories);
    json_t* repos = json_object_get(config, "repos");

    CON_GetMetrics(&CON_COLS, &CON_ROWS);

    int index = 0;
    int offset = 0;
    for (int i = 0; true; i++) {
        if (i != 0 || reposamount != 1) {
            clear_screen();
            print_topbar("Pick a repository");
    
            int printable = MIN(CON_ROWS - 4, reposamount);
            for (int j = offset; j < (offset + printable); j++) {
                json_t* repo = json_object_get(repos, json_string_value(json_array_get(repositories, j)));
                json_t* information = json_object_get(repo, "information");

                const char* provider = json_string_value(json_object_get(information, "provider"));
                const char* name = json_string_value(json_object_get(information, "name"));

                print_cursor(j - offset, index - offset);
                POSCursor(3, 3 + j);
                printf("%s: %s\n", provider, name);
            }

            print_bottombar(reposamount, offset, "A to engage, 1 (X) for settings, HOME (Start) to exit", 0);
        }
        int ret = (i == 0 && reposamount == 1) ? 1 : process_inputs(reposamount, &offset, &index, 0);
        
        if (ret == -1) break;
        else if (ret == 1) {
            const char* hostname = json_string_value(json_array_get(repositories, index));
            surf_repository(config, hostname);
        }
        else if (ret == 3) {
            open_settings();
        }
    }
    clear_screen();
}
