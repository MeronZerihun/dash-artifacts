#ifndef ENC_LIB_CPP
#define ENC_LIB_CPP

#include "enc_lib_320.h"

using namespace enc_lib_320;

enc_bool::operator enc_int() { return enc_int((int)value); }
enc_bool::operator enc_uint64() { return enc_uint64((uint64_t)value); }

// inline enc_int enc_int::operator= (enc_double v) { enc_int temp = v; value = temp.value; return *this; };
enc_char::operator enc_int() { return enc_int((int)value); }

enc_int::operator enc_double() { return enc_double((double)value); }
enc_int::operator enc_float() { return enc_float((float)value); }
// enc_int::operator enc_int        ()      {  return enc_int   ((int)                 value); }
enc_int::operator enc_uint32() { return enc_uint32((unsigned int)value); }
enc_int::operator enc_uint64() { return enc_uint64((uint64_t)value); }
enc_int::operator enc_long() { return enc_long((long)value); }
enc_int::operator enc_ulong() { return enc_ulong((unsigned long)value); }

enc_long::operator enc_double() { return enc_double((double)value); }
enc_long::operator enc_float() { return enc_float((float)value); }
enc_long::operator enc_int() { return enc_int((int)value); }
enc_long::operator enc_uint32() { return enc_uint32((unsigned int)value); }
enc_long::operator enc_uint64() { return enc_uint64((uint64_t)value); }
// enc_long::operator enc_long       ()      {  return enc_long  ((long)                value); }
enc_long::operator enc_ulong() { return enc_ulong((unsigned long)value); }

enc_ulong::operator enc_double() { return enc_double((double)value); }
enc_ulong::operator enc_float() { return enc_float((float)value); }
enc_ulong::operator enc_int() { return enc_int((int)value); }
enc_ulong::operator enc_uint32() { return enc_uint32((unsigned int)value); }
enc_ulong::operator enc_uint64() { return enc_uint64((uint64_t)value); }
enc_ulong::operator enc_long() { return enc_long((long)value); }
// enc_ulong::operator enc_ulong      ()      {  return enc_ulong ((unsigned long)       value); }

enc_uint64::operator enc_double() { return enc_double((double)value); }
enc_uint64::operator enc_float() { return enc_float((float)value); }
enc_uint64::operator enc_int() { return enc_int((int)value); }
enc_uint64::operator enc_uint32() { return enc_uint32((unsigned int)value); }
// enc_uint64::operator enc_uint64     ()      {  return enc_uint64((uint64_t)            value); }
enc_uint64::operator enc_long() { return enc_long((long)value); }
enc_uint64::operator enc_ulong() { return enc_ulong((unsigned long)value); }

enc_uint32::operator enc_double() { return enc_double((double)value); }
enc_uint32::operator enc_float() { return enc_float((float)value); }
enc_uint32::operator enc_int() { return enc_int((int)value); }
// enc_uint32::operator enc_uint32     ()      {  return enc_uint32((unsigned int)        value); }
enc_uint32::operator enc_uint64() { return enc_uint64((uint64_t)value); }
enc_uint32::operator enc_long() { return enc_long((long)value); }
enc_uint32::operator enc_ulong() { return enc_ulong((unsigned long)value); }

enc_float::operator enc_double() { return enc_double((double)value); }
// enc_float::operator enc_float      ()      {  return enc_float ((float)               value); }
enc_float::operator enc_int() { return enc_int((int)value); }
enc_float::operator enc_uint32() { return enc_uint32((unsigned int)value); }
enc_float::operator enc_uint64() { return enc_uint64((uint64_t)value); }
enc_float::operator enc_long() { return enc_long((long)value); }
enc_float::operator enc_ulong() { return enc_ulong((unsigned long)value); }

// enc_double::operator enc_double     ()      {  return enc_double((double)              value); }
enc_double::operator enc_float() { return enc_float((float)value); }
enc_double::operator enc_int() { return enc_int((int)value); }
enc_double::operator enc_uint32() { return enc_uint32((unsigned int)value); }
enc_double::operator enc_uint64() { return enc_uint64((uint64_t)value); }
enc_double::operator enc_long() { return enc_long((long)value); }
enc_double::operator enc_ulong() { return enc_ulong((unsigned long)value); }
#endif