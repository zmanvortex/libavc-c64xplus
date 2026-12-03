/******************************************************************************
 *
 * Copyright (C) 2015 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at:
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 *****************************************************************************
 * Originally developed and contributed by Ittiam Systems Pvt. Ltd, Bangalore
*/

/*
 * C64x+ single-core threading compatibility layer.
 * Requires serialized decoder API calls.
 */

#include <stdlib.h>
#include "ih264_typedefs.h"
#include "ithread.h"

UWORD32 ithread_get_handle_size(void)
{
    return sizeof(UWORD32);
}

UWORD32 ithread_get_mutex_lock_size(void)
{
    return sizeof(UWORD32);
}

WORD32 ithread_get_cond_struct_size(void)
{
    return sizeof(UWORD32);
}

WORD32 ithread_mutex_init(void *mutex)
{
    return 0;
}

WORD32 ithread_mutex_destroy(void *mutex)
{
    return 0;
}

WORD32 ithread_mutex_lock(void *mutex)
{
    return 0;
}

WORD32 ithread_mutex_unlock(void *mutex)
{
    return 0;
}

WORD32 ithread_cond_init(void *cond)
{
    return 0;
}

WORD32 ithread_cond_destroy(void *cond)
{
    return 0;
}

WORD32 ithread_cond_signal(void *cond)
{
    return 0;
}

WORD32 ithread_cond_wait(void *cond, void *mutex)
{
    abort();
    return -1;
}

WORD32 ithread_create(void *thread_handle, void *attribute,
                     void *strt, void *argument)
{
    abort();
    return -1;
}

WORD32 ithread_join(void *thread_handle, void **val_ptr)
{
    abort();
    return -1;
}

void ithread_set_name(CHAR *name)
{
}

void ithread_usleep(UWORD32 us)
{
    abort();
}

void ithread_yield(void)
{
    abort();
}
