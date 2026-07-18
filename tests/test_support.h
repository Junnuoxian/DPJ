#ifndef TEST_SUPPORT_H
#define TEST_SUPPORT_H

int test_make_directory(const char *path);
int test_path_exists(const char *path);
int test_remove_tree(const char *path);
int test_reset_directory(const char *path);

#endif
