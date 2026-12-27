// One implementation; allocation and errors remain in the calling client.
#include "compat.h"
#include "core_sjson_allocator.h"
#include <cstdlib>
static thread_local const EdukeSjsonAllocator *current;
extern "C" const EdukeSjsonAllocator *eduke_core_sjson_push(const EdukeSjsonAllocator *a)
{
    if (!a || !a->alloc || !a->realloc || !a->free || !a->fatal || !a->abort_with_reason) std::abort();
    const auto *previous = current;
    current = a;
    return previous;
}
extern "C" void eduke_core_sjson_pop(const EdukeSjsonAllocator *previous) { current = previous; }
static const EdukeSjsonAllocator &owner()
{
    if (!current) std::abort();
    return *current;
}
#define sjson_create_context eduke_core_sjson_create_context
#define sjson_destroy_context eduke_core_sjson_destroy_context
#define sjson_reset_context eduke_core_sjson_reset_context
#define sjson_decode eduke_core_sjson_decode
#define sjson_encode eduke_core_sjson_encode
#define sjson_encode_string eduke_core_sjson_encode_string
#define sjson_stringify eduke_core_sjson_stringify
#define sjson_free_string eduke_core_sjson_free_string
#define sjson_validate eduke_core_sjson_validate
#define sjson_find_element eduke_core_sjson_find_element
#define sjson_find_member eduke_core_sjson_find_member
#define sjson_find_member_nocase eduke_core_sjson_find_member_nocase
#define sjson_first_child eduke_core_sjson_first_child
#define sjson_child_count eduke_core_sjson_child_count
#define sjson_get_int eduke_core_sjson_get_int
#define sjson_get_float eduke_core_sjson_get_float
#define sjson_get_double eduke_core_sjson_get_double
#define sjson_get_string eduke_core_sjson_get_string
#define sjson_get_bool eduke_core_sjson_get_bool
#define sjson_get_floats eduke_core_sjson_get_floats
#define sjson_get_ints eduke_core_sjson_get_ints
#define sjson_get_uints eduke_core_sjson_get_uints
#define sjson_get_int16s eduke_core_sjson_get_int16s
#define sjson_get_uint16s eduke_core_sjson_get_uint16s
#define sjson_mknull eduke_core_sjson_mknull
#define sjson_mkbool eduke_core_sjson_mkbool
#define sjson_mkstring eduke_core_sjson_mkstring
#define sjson_mknumber eduke_core_sjson_mknumber
#define sjson_mkarray eduke_core_sjson_mkarray
#define sjson_mkobject eduke_core_sjson_mkobject
#define sjson_append_element eduke_core_sjson_append_element
#define sjson_prepend_element eduke_core_sjson_prepend_element
#define sjson_append_member eduke_core_sjson_append_member
#define sjson_prepend_member eduke_core_sjson_prepend_member
#define sjson_remove_from_parent eduke_core_sjson_remove_from_parent
#define sjson_delete_node eduke_core_sjson_delete_node
#define sjson_put_obj eduke_core_sjson_put_obj
#define sjson_put_array eduke_core_sjson_put_array
#define sjson_put_int eduke_core_sjson_put_int
#define sjson_put_float eduke_core_sjson_put_float
#define sjson_put_double eduke_core_sjson_put_double
#define sjson_put_bool eduke_core_sjson_put_bool
#define sjson_put_string eduke_core_sjson_put_string
#define sjson_put_floats eduke_core_sjson_put_floats
#define sjson_put_ints eduke_core_sjson_put_ints
#define sjson_put_strings eduke_core_sjson_put_strings
#define sjson_put_uints eduke_core_sjson_put_uints
#define sjson_put_int16s eduke_core_sjson_put_int16s
#define sjson_put_uint16s eduke_core_sjson_put_uint16s
#define sjson_check eduke_core_sjson_check

#define ABORT_IF_F(cond, reason) do { if (cond) { owner().abort_with_reason((reason), __FILE__, __LINE__); std::abort(); } } while (0)
#define SJSON_IMPLEMENT
#define sjson_malloc(user, size) ((void)(user), owner().alloc((size), __LINE__, __FILE__, EDUKE32_FUNCTION))
#define sjson_free(user, ptr) ((void)(user), owner().free(ptr))
#define sjson_realloc(user, ptr, size) ((void)(user), owner().realloc((ptr), (size), __LINE__, __FILE__, EDUKE32_FUNCTION))
#define sjson_out_of_memory() do { sjson_assert(0 && "Out of memory"); owner().fatal(__LINE__, __FILE__, EDUKE32_FUNCTION); } while(0)
#include "sjson.h"
