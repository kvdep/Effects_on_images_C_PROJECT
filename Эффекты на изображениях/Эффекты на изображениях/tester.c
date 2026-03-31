#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <direct.h> // Для _mkdir на Windows

#define SZ 1024

typedef struct {
    int id;
    const char* name;
    int num_vars;
    const char* args[5];
    const char* labels[5]; // Используем <br> для переноса строк
} FilterDef;

FilterDef defs[] = {
    {0, "Sort", 1, {""}, {""}},
    {1, "Edge", 1, {""}, {""}},
    {2, "Noise", 3, {"0.05", "0.1", "0.2"}, {"p=0.05", "p=0.1", "p=0.2"}},
    {3, "Invert", 1, {"0"}, {""}},
    {4, "Contrast", 3, {"0.5", "1.5", "2.0"}, {"val=0.5", "val=1.5", "val=2.0"}},
    {5, "Blur", 3, {"2", "5", "10"}, {"r=2", "r=5", "r=10"}},
    {6, "Pxl", 3, {"4", "8", "16"}, {"s=4", "s=8", "s=16"}},
    {7, "Lens", 3, {"0.2", "0.5", "-0.3"}, {"k=0.2", "k=0.5", "k=-0.3"}},
    {8, "Smudge", 3, {"5", "10", "20"}, {"len=5", "len=10", "len=20"}},
    {9, "Shadow", 2, {"5 5 10 0.5 50", "10 10 20 0.8 100"},
        {"dx=5<br>dy=5<br>len=10<br>str=0.5<br>th=50", "dx=10<br>dy=10<br>len=20<br>str=0.8<br>th=100"}}
};

void create_dir(const char* path) {
    _mkdir(path);
}

int main() {
    create_dir("temp");
    DIR* d = opendir("./input");
    if (!d) return 1;

    struct dirent* dir;
    while ((dir = readdir(d)) != NULL) {
        if (strstr(dir->d_name, ".png") || strstr(dir->d_name, ".jpg")) {
            // Создаем папку для конкретного изображения
            char img_dir[SZ], html_path[SZ];
            snprintf(img_dir, SZ, "temp/%s", dir->d_name);
            create_dir(img_dir);
            snprintf(html_path, SZ, "report_%s.html", dir->d_name);

            FILE* f = fopen(html_path, "w");
            fprintf(f, "<html><head><style>body{font-family:sans-serif;background:#222;color:#eee;} "
                "table{border-collapse:collapse;width:100%;} td{border:1px solid #555;padding:10px;vertical-align:top;}"
                "img{max-width:200px;display:block;margin:auto;border-radius:4px;} "
                ".lbl{font-size:11px;color:#aaa;margin-top:5px;white-space:pre-wrap;text-align:center;}"
                "h1{text-align:center;}</style></head><body><h1>%s</h1><table>", dir->d_name);

            fprintf(f, "<tr><td><b>Original</b></td><td colspan='3'><img src='./input/%s'></td></tr>", dir->d_name);

            for (int i = 0; i < 10; i++) {
                fprintf(f, "<tr><td><b>%s</b></td>", defs[i].name);
                for (int v = 0; v < defs[i].num_vars; v++) {
                    char out[SZ], cmd[SZ];
                    snprintf(out, SZ, "%s/out_%d_%d.png", img_dir, i, v);
                    snprintf(cmd, SZ, ".\\main.exe ./input/%s %s %d %s", dir->d_name, out, defs[i].id, defs[i].args[v]);

                    system(cmd);
                    fprintf(f, "<td><img src='%s'><div class='lbl'>%s</div></td>", out, defs[i].labels[v]);
                }
                fprintf(f, "</tr>");
            }
            fprintf(f, "</table></body></html>");
            fclose(f);
            printf("Generated %s\n", html_path);
        }
    }
    closedir(d);
    return 0;
}