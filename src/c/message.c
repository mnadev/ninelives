#include "message.h"
#include <stdlib.h>

bool message_int(DictionaryIterator *iter, uint32_t key, int32_t *out) {
  const Tuple *tuple = dict_find(iter, key);
  if (!tuple) {
    return false;
  }
  switch (tuple->type) {
    case TUPLE_CSTRING:
      *out = atoi(tuple->value->cstring);
      return true;
    case TUPLE_INT:
      *out = tuple->length == 1 ? tuple->value->int8
           : tuple->length == 2 ? tuple->value->int16
           : tuple->value->int32;
      return true;
    case TUPLE_UINT:
      *out = tuple->length == 1 ? tuple->value->uint8
           : tuple->length == 2 ? tuple->value->uint16
           : (int32_t)tuple->value->uint32;
      return true;
    default:
      return false;
  }
}
