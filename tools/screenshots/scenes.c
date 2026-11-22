// Scenes for the UI screenshots. Each scene starts from a clean slate (own
// process), builds a screen with the real UI code and saves a PNG named like
// its design in docs/design/screens/.
// Run: screenshots [--out DIR] [scene ...]
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "render.h"
#include "ui_boot.h"

typedef struct {
    const char *name;
    bool (*run)(void);
} scene_t;

static bool scene_boot(void)
{
    render_begin();
    render_set_landscape(true);
    ui_boot_show();
    render_advance(100);
    return render_save("01-boot");
}

static const scene_t SCENES[] = {
    { "01-boot", scene_boot },
};

#define SCENE_COUNT (sizeof(SCENES) / sizeof(SCENES[0]))

static int run_scene(const scene_t *scene)
{
    fflush(stdout);
    const pid_t pid = fork();
    if (pid == 0) {
        _exit(scene->run() ? 0 : 1);
    }
    int status = 0;
    if (pid < 0 || waitpid(pid, &status, 0) < 0) {
        return 1;
    }
    return WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 0 : 1;
}

int main(int argc, char **argv)
{
    int first = 1;
    if (argc > 2 && strcmp(argv[1], "--out") == 0) {
        render_set_output(argv[2]);
        first = 3;
    }
    int failed = 0;
    if (first >= argc) {
        for (size_t i = 0; i < SCENE_COUNT; i++) {
            failed |= run_scene(&SCENES[i]);
        }
    }
    for (int a = first; a < argc; a++) {
        bool found = false;
        for (size_t i = 0; i < SCENE_COUNT; i++) {
            if (strcmp(argv[a], SCENES[i].name) == 0) {
                failed |= run_scene(&SCENES[i]);
                found = true;
            }
        }
        if (!found) {
            fprintf(stderr, "unknown scene %s\n", argv[a]);
            failed = 1;
        }
    }
    return failed;
}
