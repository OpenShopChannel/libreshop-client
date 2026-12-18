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


// needed for MIN
#include <sys/param.h>

#include <jansson.h>
#include <zip.h>

#include "debug.h"
#include "config.h"
#include "main.h"

#include "acknowledgements_json.h"

void clear_screen() {
    printf("\x1b[2J");
}

void print_topbar(char* msg) {
    int spacesneeded = 77 - OVERSCAN_X * 2 -     11    -   2  - strlen(msg) - strlen(VERSION);
    /*                                      LibreShop_v spaces */
    char buf[spacesneeded + 1];
    for (int i = 0; i < spacesneeded; i++) {
        buf[i] = ' ';
    }
    buf[spacesneeded] = '\0';
    printf(OVERSCAN_Y_LINES OVERSCAN_X_SPACES "%s %s LibreShop v" VERSION "\n" LINE, msg, buf);
}

// these pointer stuff are so confusing. damn im a javascript dev do yall think i need this in my life
int process_inputs(int limit, int* offset, int* index, int noscroll) {
    int canDisplayAmount = MIN(25 - OVERSCAN_Y_TIMES_2, limit - *(int*)offset);
    int maxOffset = MAX(0, limit - canDisplayAmount);
    int endOfIndex = *(int*)offset + canDisplayAmount;

    //printf("\x1b[27;20H");
    //printf("   l %d o %d i %d cDA %d mO %d eOI %d   ", limit, *(int*)offset, *(int*)index, canDisplayAmount, maxOffset, endOfIndex);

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
    char cur[OVERSCAN_X + 1];
    strncpy(cur, OVERSCAN_X_SPACES, OVERSCAN_X + 1);
    if (currentfile == cursor) cur[OVERSCAN_X - 2] = '>';
    printf("%s", cur);
}

void print_bottombar(int limit, int offset, int file, char* bottom, int noscroll) {
    for (int i = file; i < (24 - OVERSCAN_Y_TIMES_2); i++) {
        printf("\n");
    }
    int start = offset + 1;
    int end = offset + MIN(25 - OVERSCAN_Y_TIMES_2, limit);
   
    int linelen =    8   + INTLEN(start) + 1 + INTLEN(end) + 4  + INTLEN(limit) +  1 ;
    /*            showing                        -                       of                         nul */
    if (noscroll) linelen = 1;
    char* wholeline = malloc(linelen);
    if (!noscroll) sprintf(wholeline, "showing %d-%d of %d", start, end, limit);
    else wholeline[0] = '\0';

    int bottomlen = strlen(bottom);
    int spaces = 77 - OVERSCAN_X * 2 - (linelen - 1) - bottomlen;

    char buf[spaces + 1];
    buf[spaces] = '\0';
    for (int i = 0; i < spaces; i++) {
        buf[i] = ' ';
    }

    printf(LINE OVERSCAN_X_SPACES "%s%s%s", wholeline, buf, bottom);
    
    free(wholeline);
}

void progress_bar(int percent, int line) {
    float total = OVERSCAN_X_PROGRESS / 100.0f;
    int bars = percent * total;

    printf("\x1b[%d;%dH", line, OVERSCAN_X + 2);

    char buf[OVERSCAN_X_PROGRESS + 1];
    for (int i = 0; i < OVERSCAN_X_PROGRESS; i++) {
        if (i < bars) buf[i] = '#';
        else buf[i] = ' ';
    }
    buf[OVERSCAN_X_PROGRESS] = '\0';
    printf("%s", buf);

    printf("\x1b[2B\x1b[4D");
    for (int i = 0; i < (3 - INTLEN(percent)); i++) {
        printf(" ");
    }
    printf("%d%% ", percent);
}

float total_bar = 0;

void download_bar(void* data) {
    response_fd* res = data;
    float percent = (res->sz / total_bar) * 100;
    progress_bar(percent, 14);
}

void download_app(const char* appname, const char* _hostname, json_t* app) {
    json_t* archive = json_object_get(json_object_get(app, "assets"), "archive");

    char* title = malloc(12 + strlen(appname) + 1);
    sprintf(title, "Downloading %s", appname);
    char* hostname = strdup(_hostname);

    clear_screen();
    print_topbar(title);

    int center = (25 - OVERSCAN_Y_TIMES_2) / 2;
    for (int i = 0; i < (25 - OVERSCAN_Y_TIMES_2); i++) {
        if (i == (center - 1) || i == (center + 1)) printf("%.*s%s", PGLN);
        else if (i == center) printf("%.*s%s", PGLC);
        else if (i == (center + 2)) printf("%.*s%s", PGLB);
        else printf("\n");
    }

    print_bottombar(0, 0, 24, "Please wait until the bars finish.", 1);

    FILE* fp = fopen(APPS_DIR "/temp.zip", "wb+");
    if(!fp) {
        printf("\nError opening file!\n");
        sleep(3);
    }
    response_fd data;
    data.fd = fp;

    char* zip_url = strdup(json_string_value(json_object_get(archive, "url")));

    total_bar = json_integer_value(json_object_get(archive, "size"));
    dl_set_file_chunk_cb(download_bar);
    dl_download_from_url_to_file(zip_url, &data);
    dl_set_file_chunk_cb(NULL);
    fseek(fp, 0, SEEK_SET);

    printf("\x1b[9;0H");
    for (int i = 0; i < 9; i++) {
        if (i == 0 || i == 2 || i == 5 || i == 7) printf("%.*s%s", PGLN);
        else if (i == 1 || i == 6) printf("%.*s%s", PGLC);
        else if (i == 3) printf("%.*s%s", PGIN);
        else if (i == 4) printf(BLNK);
        else if (i == 8) printf("%.*s%s", PGEX);
    }
    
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

        printf("\x1b[12;0H" BLNK "\x1b[1A" OVERSCAN_X_SPACES "  (%d/%d) Extracting file %s\x1b[12;%dH%%", i + 1, entryamount, filename, 77 - OVERSCAN_X - 3);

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
    fclose(fp);
    zip_close(zip);

    printf("\x1b[17;%dH(3/3) Installation complete.", OVERSCAN_X + 2);
    printf("\x1b[%d;%dH     Press any button to continue.", 28 - OVERSCAN_Y, 43 - OVERSCAN_X);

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

void app_info(json_t* config, const char* hostname, json_t* app) {
    char* name = strdup(json_string_value(json_object_get(app, "name")));
    const char* version = json_string_value(json_object_get(app, "version"));
    const char* authors = json_string_value(json_object_get(app, "author"));
    int downloads = json_integer_value(json_object_get(app, "downloads"));
    time_t release_ts = json_integer_value(json_object_get(app, "release_date"));
    float app_size = json_integer_value(json_object_get(app, "uncompressed_size"));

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

    FILE* temp = fopen(APPS_DIR "/temp.txt", "w+");

    int i = 77, j, lines = 0;
    
    fprintf(temp, OVERSCAN_X_SPACES "App name: %s", name);
    for (j = ftell(temp); j < i; j++) fputc(' ', temp);
    lines++, i += 77;

    fprintf(temp, OVERSCAN_X_SPACES "App version: %s", version);
    for (j = ftell(temp); j < i; j++) fputc(' ', temp);
    lines++, i += 77;

    fprintf(temp, OVERSCAN_X_SPACES "Created by %s", authors);
    for (j = ftell(temp); j < i; j++) fputc(' ', temp);
    lines++, i += 77;

    fprintf(temp, OVERSCAN_X_SPACES "Download count : %d", downloads);
    for (j = ftell(temp); j < i; j++) fputc(' ', temp);
    lines++, i += 77;
    
    fprintf(temp, OVERSCAN_X_SPACES "App size : %s", size_str);
    for (j = ftell(temp); j < i; j++) fputc(' ', temp);
    lines++, i += 77*2;
    
    fprintf(temp, OVERSCAN_X_SPACES "Released on %s", timestring);
    for (j = ftell(temp); j < i; j++) fputc(' ', temp);
    lines += 2;
   
    const char* description = json_string_value(json_object_get(json_object_get(app, "description"), "long"));
    if (description) {
        int desclen = strlen(description);

        for (i = 0; i < desclen; j = 0) {
            fprintf(temp, OVERSCAN_X_SPACES);

            for (j = i; j < (i + OVERSCAN_X_WRAP_TO) && j < desclen && description[j] != '\n'; j++) {
                if (description[j] != '\t') fputc(description[j], temp);
                else fputc(' ', temp);
            }

            int backupI = i;
            i = j + (description[j] == '\n');

            for ((void)j; j < (backupI + OVERSCAN_X_WRAP_TO); j++) {
                fputc(' ', temp);
            }

            fprintf(temp, OVERSCAN_X_SPACES);
            lines++;
        }
    }
    clear_screen();
    print_topbar(name);

    printf("\n\n\n     Getting icon...Please wait");

    uint8_t* icon_buff = NULL;
    char* icon_path = calloc(12 + strlen(json_string_value(json_object_get(app, "slug"))) + 4 + 1, 1);
    sprintf(icon_path, "/apps_icons/%s.png", json_string_value(json_object_get(app, "slug")));
    FILE* fp = fopen(icon_path, "rb");
    struct stat st;
    if(fp) {
        fstat(fileno(fp), &st);
        long f_size = st.st_size;
        icon_buff = malloc(f_size);
        fread(icon_buff, 1, f_size, fp);
        fclose(fp);
        printf("\n f_size %ld", f_size);
        sleep(1);
    } else {
        printf("Failed!");
        sleep(1);
    }

    int index = 0;
    int offset = 0;
    char line[78];
    line[77] = '\0';
    while(true) {
        clear_screen();
        print_topbar(name);

        fseek(temp, offset * 77, SEEK_SET);

        int printable = MIN(25 - OVERSCAN_Y_TIMES_2, lines);
        for (int k = offset; k < (offset + printable); k++) {
            fread(line, 77, 1, temp);
            printf("%s", line);
        }

        print_bottombar(lines, offset, printable - 1, "A to download, B for back, HOME (Start) to exit", 0);
        if(icon_buff) draw_icon(icon_buff);
        int ret = process_inputs(lines, &offset, &index, 1);
        if (ret == 2) break;
        else if (ret == -1) {
            clear_screen();
            printf("Exiting...\n");
            exit(0);
        }
        else if (ret == 1) {
            download_app(name, hostname, app);
        }
    }

    if(icon_buff) free(icon_buff);
    free(name);
    fclose(temp);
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
    while(true) {
        clear_screen();
        print_topbar(title);

        int printable = MIN(25 - OVERSCAN_Y_TIMES_2, appsamount);
        for (int i = offset; i < (offset + printable); i++) {
            json_t* app = json_array_get(apps, i);
            
            print_cursor(i, index);
            printf("%s\n", json_string_value(json_object_get(app, "name")));
        }

        print_bottombar(appsamount, offset, printable - 1, "A to engage, B for back, HOME (Start) to exit", 0);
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
char* zip_url = "https://hbb1.oscwii.org/hbb/homebrew_browser/temp_files.zip";
void download_icons(const char* hostname, size_t zip_size) {
    char* title = malloc(12 + 5 + 1);
    sprintf(title, "Downloading icons");

    clear_screen();
    print_topbar(title);

    int center = (25 - OVERSCAN_Y_TIMES_2) / 2;
    for (int i = 0; i < (25 - OVERSCAN_Y_TIMES_2); i++) {
        if (i == (center - 1) || i == (center + 1)) printf("%.*s%s", PGLN);
        else if (i == center) printf("%.*s%s", PGLC);
        else if (i == (center + 2)) printf("%.*s%s", PGLB);
        else printf("\n");
    }

    print_bottombar(0, 0, 24, "Please wait until the download finish.", 1);

    FILE* fp = fopen(APPS_DIR "/icons.zip", "wb+");
    if(!fp) {
        printf("\nError opening file!\n");
        sleep(3);
    }
    response_fd data;
    data.fd = fp;

    total_bar = zip_size;
    dl_set_file_chunk_cb(download_bar);
    dl_download_from_url_to_file(zip_url, &data);
    dl_set_file_chunk_cb(NULL);
    fseek(fp, 0, SEEK_SET);

    printf("\x1b[9;0H");
    for (int i = 0; i < 9; i++) {
        if (i == 0 || i == 2 || i == 5 || i == 7) printf("%.*s%s", PGLN);
        else if (i == 1 || i == 6) printf("%.*s%s", PGLC);
        else if (i == 3) printf("%.*s%s", PGIN);
        else if (i == 4) printf(BLNK);
        else if (i == 8) printf("%.*s%s", PGEX);
    }
    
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
        check = opendir("/apps_icons/");
        if (!check) {
            if (mkdir("/apps_icons/", 0600) != 0) {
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

        char* filename = malloc(strlen(stat.name) + 12 + 2);
        sprintf(filename, "/apps_icons/%s", stat.name);

        printf("\x1b[12;0H" BLNK "\x1b[1A" OVERSCAN_X_SPACES "  (%d/%d) Extracting file %s\x1b[12;%dH%%", i + 1, entryamount, filename, 77 - OVERSCAN_X - 3);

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

    printf("\x1b[17;%dH(3/3) Installation complete.", OVERSCAN_X + 2);
    printf("\x1b[%d;%dH     Press any button to continue.", 28 - OVERSCAN_Y, 43 - OVERSCAN_X);

    while(true) {
        VIDEO_WaitVSync();
        PAD_ScanPads();  
        WPAD_ScanPads();
        if (WPAD_ButtonsDown(0) || PAD_ButtonsDown(0)) break;
    }

    free(title);
}

void surf_repository(json_t* config, const char* hostname, FILE* _config) {
    json_t* repos = json_object_get(config, "repos");
    json_t* repo = json_object_get(repos, hostname);
    json_t* information = json_object_get(repo, "information");

    json_t* categories = json_object_get(information, "available_categories");
    int arraysize = json_array_size(categories);

    const char* name = json_string_value(json_object_get(information, "name"));
    size_t zip_size = 0;
    int ret = dl_get_size_from_url(zip_url, &zip_size);
    if(json_integer_value(json_object_get(config, "download_zip_dialog")) &&
     zip_size != json_integer_value(json_object_get(config, "icons_zip_size")))
    {
        download_icons(hostname, zip_size);
        json_object_set(config, "icons_zip_size", json_integer(zip_size));
        json_dumpf(config, _config, JSON_INDENT(2));
    }
    char* title = malloc(strlen(name) + 1 + 8);
    sprintf(title, "Surfing %s", name);

    int index = 0;
    int offset = 0;
    while(true) {
        clear_screen();
        print_topbar(title);

        int processed = MIN(25 - OVERSCAN_Y_TIMES_2, arraysize);
        for (int i = offset; i < (offset + processed); i++) {
            json_t* category = json_array_get(categories, i);

            print_cursor(i, index);
            printf("%s\n", json_string_value(json_object_get(category, "display_name")));
        }

        print_bottombar(arraysize, offset, processed - 1, "A to engage, B for back, HOME (Start) to exit", 0);
        int ret = process_inputs(arraysize, &offset, &index, 0);
        if (ret == 2) break;
        else if (ret == -1) {
            clear_screen();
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

        int printable = MIN(25 - OVERSCAN_Y_TIMES_2, lines);
        for (int k = offset; k < (offset + printable); k++) {
            for (int l = 0; l < 77; l++) {
                buf[l] = acknowledgements_json[l + (k * 77)];
            }
            printf("%s", buf);
        }

        print_bottombar(lines, offset, printable - 1, "B for back, HOME (Start) to exit", 0);

        int ret = process_inputs(lines, &offset, &index, 1);
        if (ret == 2) break;
        else if (ret == -1) {
            clear_screen();
            printf("Exiting...\n");
            exit(0);
        }
    }
}

void start_tui(json_t* config, FILE* _config) {
    json_t* repositories = json_object_get(config, "repositories");
    int reposamount = json_array_size(repositories);
    json_t* repos = json_object_get(config, "repos");

    int index = 0;
    int offset = 0;
    for (int i = 0; true; i++) {
        if (i != 0 || reposamount != 1) {
            clear_screen();
            print_topbar("Pick a repository");
    
            int printable = MIN(25 - OVERSCAN_Y_TIMES_2, reposamount);
            for (int j = offset; j < (offset + printable); j++) {
                json_t* repo = json_object_get(repos, json_string_value(json_array_get(repositories, j)));
                json_t* information = json_object_get(repo, "information");

                const char* provider = json_string_value(json_object_get(information, "provider"));
                const char* name = json_string_value(json_object_get(information, "name"));

                print_cursor(j, index);
                printf("%s: %s\n", provider, name);
            }

            print_bottombar(reposamount, offset, printable - 1, "A to engage, 1 (X) for settings, HOME (Start) to exit", 0);
        }
        int ret = (i == 0 && reposamount == 1) ? 1 : process_inputs(reposamount, &offset, &index, 0);

        if (ret == -1) break;
        else if (ret == 1) {
            const char* hostname = json_string_value(json_array_get(repositories, index));
            surf_repository(config, hostname, _config);
        }
        else if (ret == 3) {
            open_settings();
        }
    }
}
