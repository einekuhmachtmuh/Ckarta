#include "../c/config/ck_config.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static int apply_class_path(void *data, size_t argc,
        const char *const *argv, size_t line, char *error, size_t error_size)
{
    (void)line;

    if (argc != 1)
    {
        if (error != NULL && error_size > 0)
        {
            (void)snprintf(error, error_size, "class_path requires one value");
        }
        return -1;
    }

    return ck_config_set_class_path(data, argv[0], error, error_size);
}

static const ck_config_directive_t directives[] = {
    { "class_path", apply_class_path }
};

static void assert_config(const ck_config_t *config,
        const char *class_path, int configured)
{
    assert(config->class_path != NULL);
    assert(strcmp(config->class_path, class_path) == 0);
    assert(config->class_path_configured == configured);
}

static void expect_load_failure(ck_config_t *config, const char *path,
        char *error, size_t error_size)
{
    memset(error, 0, error_size);
    assert(ck_config_load_file(config, path, directives,
            sizeof(directives) / sizeof(directives[0]),
            error, error_size) != 0);
    assert(error[0] != '\0');
}

int main(void)
{
    ck_config_t config;
    char error[256];

    memset(&config, 0, sizeof(config));
    memset(error, 0, sizeof(error));
    assert(ck_config_init(&config) == 0);
    assert_config(&config, "build/classes", 0);

    /* A valid first directive must not leak through a later unknown one. */
    expect_load_failure(&config, "tests/config/late-invalid.conf",
            error, sizeof(error));
    assert_config(&config, "build/classes", 0);

    /* Syntax and file-open failures must preserve the same configuration. */
    expect_load_failure(&config, "tests/config/invalid.conf",
            error, sizeof(error));
    assert_config(&config, "build/classes", 0);
    expect_load_failure(&config, "tests/config/missing.conf",
            error, sizeof(error));
    assert_config(&config, "build/classes", 0);

    /* A fully valid file commits its new value and configured flag. */
    assert(ck_config_load_file(&config, "tests/config/valid.conf", directives,
            sizeof(directives) / sizeof(directives[0]),
            error, sizeof(error)) == 0);
    assert_config(&config, "configured/classes", 1);

    /* A failed subsequent load cannot damage an already committed snapshot. */
    expect_load_failure(&config, "tests/config/late-invalid.conf",
            error, sizeof(error));
    assert_config(&config, "configured/classes", 1);

    ck_config_destroy(&config);
    printf("CKARTA_CONFIG_LOAD_TRANSACTION_OK\n");
    return 0;
}
