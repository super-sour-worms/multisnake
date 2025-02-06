#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>


#ifndef CIMPLE_TARGET_TIME
    #if defined(CIMPLE_TARGET_FREQ)
        #define CIMPLE_TARGET_TIME 1. / CIMPLE_TARGET_FREQ
    #else
        #define CIMPLE_TARGET_TIME 0.
    #endif
#endif

#define PROFILE(call) \
    cimple_start_segment((#call)); \
    (call); \
    cimple_end_segment();


struct InternalCimpleSegment {
    char *name;
    double start_time, end_time;
    struct InternalCimpleSegment *parent, *children;
    size_t children_number, children_capacity;
};

struct InternalCimpleSegment *internal_cimple_current_seg = NULL;


void internal_cimple_call_destroy(struct InternalCimpleSegment *call) {
    for (size_t i = 0; i < call->children_number; i++) {
        internal_cimple_call_destroy(&call->children[i]);
    }
    free(call->name);
    free(call->children);
}

double internal_cimple_get_time() {
    struct timespec spec;
    clock_gettime(CLOCK_MONOTONIC, &spec);
    return spec.tv_sec + (spec.tv_nsec / 1.e9);
}

void internal_cimple_dump_profiling_info(const struct InternalCimpleSegment *call, int depth) {
    for (int i = 0; i < depth; i++) {
        printf("    ");
    }
    double self_execution_time = call->end_time - call->start_time;
    double time_percentage = 1;
    if (call->parent != NULL) {
        time_percentage = self_execution_time / (call->parent->end_time - call->parent->start_time);
    }
    printf("%s %10.3f%% (%.3fus)\n", call->name, time_percentage * 100, self_execution_time * 1000000);
    for (size_t i = 0; i < call->children_number; i++) {
        internal_cimple_dump_profiling_info(&call->children[i], depth + 1);
    }
}

void cimple_start_segment(char *seg_name) {
    if (internal_cimple_current_seg == NULL) {
        internal_cimple_current_seg = malloc(sizeof(struct InternalCimpleSegment));
        *internal_cimple_current_seg = (struct InternalCimpleSegment) {
            .name = malloc(strlen(seg_name) + 1),
            .start_time = internal_cimple_get_time(),
            .end_time = 0,
            .parent = NULL,
            .children = malloc(0),
            .children_number = 0,
            .children_capacity = 0,
        };
        strcpy(internal_cimple_current_seg->name, seg_name);
        return;
    }
    if (internal_cimple_current_seg->children_number + 1 > internal_cimple_current_seg->children_capacity) {
        internal_cimple_current_seg->children_capacity += 4;
        struct InternalCimpleSegment *new_children = malloc(internal_cimple_current_seg->children_capacity
                                                            * sizeof(struct InternalCimpleSegment));
        memcpy(new_children, internal_cimple_current_seg->children,
               internal_cimple_current_seg->children_number * sizeof(struct InternalCimpleSegment));
        for (size_t i = 0; i < internal_cimple_current_seg->children_number; i++) {
            for (size_t j = 0; j < new_children[i].children_number; j++) {
                new_children[i].children[j].parent = &new_children[i];
            }
        }
        free(internal_cimple_current_seg->children);
        internal_cimple_current_seg->children = new_children;
    }

    internal_cimple_current_seg->children_number += 1;
    internal_cimple_current_seg->children[internal_cimple_current_seg->children_number - 1] = (struct InternalCimpleSegment) {
        .name = malloc(strlen(seg_name) + 1),
        .start_time = internal_cimple_get_time(),
        .end_time = 0,
        .parent = internal_cimple_current_seg,
        .children = malloc(0),
        .children_number = 0,
        .children_capacity = 0,
    };
    internal_cimple_current_seg = &internal_cimple_current_seg->children[internal_cimple_current_seg->children_number - 1];
    strcpy(internal_cimple_current_seg->name, seg_name);
}

void cimple_end_segment() {
    internal_cimple_current_seg->end_time = internal_cimple_get_time();
    if (internal_cimple_current_seg->parent == NULL) {
        double exec_time = internal_cimple_current_seg->end_time - internal_cimple_current_seg->start_time;
        if (exec_time > CIMPLE_TARGET_TIME) {
            internal_cimple_dump_profiling_info(internal_cimple_current_seg, 0);
            printf("\n");
        }
        internal_cimple_call_destroy(internal_cimple_current_seg);
        free(internal_cimple_current_seg);
        internal_cimple_current_seg = NULL;
        return;
    }
    internal_cimple_current_seg = internal_cimple_current_seg->parent;
}
