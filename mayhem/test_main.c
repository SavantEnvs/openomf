// CUnit runner for the upstream unit tests that link without the SDL/GL engine. Mirrors
// testing/test_main.c, with the text layout/markup, sound tracker (null audio backend) and video common
// suites included; the engine symbols those link against but never reach are in mayhem/test_stubs.c.
// Left out of upstream's list: none that this build can link. Built by mayhem/build.sh with normal flags.
#include <CUnit/Basic.h>
#include <CUnit/CUnit.h>
#include <stdio.h>

void str_test_suite(CU_pSuite suite);
void hashmap_test_suite(CU_pSuite suite);
void vector_test_suite(CU_pSuite suite);
void list_test_suite(CU_pSuite suite);
void array_test_suite(CU_pSuite suite);
void path_test_suite(CU_pSuite suite);
void smallbuffer_test_suite(CU_pSuite suite);
void sstream_test_suite(CU_pSuite suite);
void time_test_suite(CU_pSuite suite);
void cp437_test_suite(CU_pSuite suite);
void af_test_suite(CU_pSuite suite);
void bk_test_suite(CU_pSuite suite);
void palette_test_suite(CU_pSuite suite);
void rec_test_suite(CU_pSuite suite);
void trn_test_suite(CU_pSuite suite);
void script_test_suite(CU_pSuite suite);
void script_reader_test_suite(CU_pSuite suite);
void ringbuffer_test_suite(CU_pSuite suite);
void c_string_util_test_suite(CU_pSuite suite);
void sprite_packer_test_suite(CU_pSuite suite);
void fixedpt_str_test_suite(CU_pSuite suite);
void text_layout_test_suite(CU_pSuite suite);
void text_markup_test_suite(CU_pSuite suite);
void video_common_test_suite(CU_pSuite suite);
void sound_tracker_test_suite(CU_pSuite suite);
int text_markup_suite_init(void);
int text_markup_suite_free(void);
int sound_tracker_suite_init(void);
int sound_tracker_suite_free(void);

int main(void) {
    CU_pSuite suite = NULL;
    int ret = 0;

    if(CU_initialize_registry() != CUE_SUCCESS) {
        return CU_get_error();
    }
    suite = CU_add_suite("String", NULL, NULL);
    if(suite == NULL) {
        goto end;
    }
    str_test_suite(suite);
    suite = CU_add_suite("Hashmap", NULL, NULL);
    if(suite == NULL) {
        goto end;
    }
    hashmap_test_suite(suite);
    suite = CU_add_suite("Vector", NULL, NULL);
    if(suite == NULL) {
        goto end;
    }
    vector_test_suite(suite);
    suite = CU_add_suite("List", NULL, NULL);
    if(suite == NULL) {
        goto end;
    }
    list_test_suite(suite);
    suite = CU_add_suite("Array", NULL, NULL);
    if(suite == NULL) {
        goto end;
    }
    array_test_suite(suite);
    suite = CU_add_suite("Path", NULL, NULL);
    if(suite == NULL) {
        goto end;
    }
    path_test_suite(suite);
    suite = CU_add_suite("Smallbuffer", NULL, NULL);
    if(suite == NULL) {
        goto end;
    }
    smallbuffer_test_suite(suite);
    suite = CU_add_suite("String stream", NULL, NULL);
    if(suite == NULL) {
        goto end;
    }
    sstream_test_suite(suite);
    suite = CU_add_suite("Time", NULL, NULL);
    if(suite == NULL) {
        goto end;
    }
    time_test_suite(suite);
    suite = CU_add_suite("Code Page 437", NULL, NULL);
    if(suite == NULL) {
        goto end;
    }
    cp437_test_suite(suite);
    suite = CU_add_suite("AF files", NULL, NULL);
    if(suite == NULL) {
        goto end;
    }
    af_test_suite(suite);
    suite = CU_add_suite("BK files", NULL, NULL);
    if(suite == NULL) {
        goto end;
    }
    bk_test_suite(suite);
    suite = CU_add_suite("Palettes", NULL, NULL);
    if(suite == NULL) {
        goto end;
    }
    palette_test_suite(suite);
    suite = CU_add_suite("REC files", NULL, NULL);
    if(suite == NULL) {
        goto end;
    }
    rec_test_suite(suite);
    suite = CU_add_suite("TRN files", NULL, NULL);
    if(suite == NULL) {
        goto end;
    }
    trn_test_suite(suite);
    suite = CU_add_suite("Script", NULL, NULL);
    if(suite == NULL) {
        goto end;
    }
    script_test_suite(suite);
    suite = CU_add_suite("Script Reader", NULL, NULL);
    if(suite == NULL) {
        goto end;
    }
    script_reader_test_suite(suite);
    suite = CU_add_suite("Ringbuffer", NULL, NULL);
    if(suite == NULL) {
        goto end;
    }
    ringbuffer_test_suite(suite);
    suite = CU_add_suite("C String Util", NULL, NULL);
    if(suite == NULL) {
        goto end;
    }
    c_string_util_test_suite(suite);
    suite = CU_add_suite("Sprite Packer", NULL, NULL);
    if(suite == NULL) {
        goto end;
    }
    sprite_packer_test_suite(suite);
    suite = CU_add_suite("Fixed Point String Printing", NULL, NULL);
    if(suite == NULL) {
        goto end;
    }
    fixedpt_str_test_suite(suite);
    suite = CU_add_suite("Text Layout", NULL, NULL);
    if(suite == NULL) {
        goto end;
    }
    text_layout_test_suite(suite);
    suite = CU_add_suite("Text Markup", text_markup_suite_init, text_markup_suite_free);
    if(suite == NULL) {
        goto end;
    }
    text_markup_test_suite(suite);
    suite = CU_add_suite("Video Common", NULL, NULL);
    if(suite == NULL) {
        goto end;
    }
    video_common_test_suite(suite);
    suite = CU_add_suite("Sound Tracker", sound_tracker_suite_init, sound_tracker_suite_free);
    if(suite == NULL) {
        goto end;
    }
    sound_tracker_test_suite(suite);

    CU_basic_set_mode(CU_BRM_VERBOSE);
    CU_basic_run_tests();
end:
    if(CU_get_number_of_tests_failed() != 0) {
        ret = 1;
    }
    CU_ErrorCode cu_err = CU_get_error();
    if(cu_err != CUE_SUCCESS) {
        fprintf(stderr, "CUnit error: %s\n", CU_get_error_msg());
        ret = 1;
    }
    CU_cleanup_registry();
    return ret;
}
