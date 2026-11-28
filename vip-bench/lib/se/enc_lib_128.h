#ifndef ENC_LIB_H
#define ENC_LIB_H

#include <iostream>

namespace enc_lib_128
{

    /************************************************************************************/
    // Note: Defining the assignment operator causes an ambiguity for casting, thus has been commented out
    /* Types defined in this file:                                                      */
    /************************************************************************************/
    struct enc_bool;
    struct enc_int;
    struct enc_long;
    struct enc_ulong;
    struct enc_uint32;
    struct enc_uint64;
    struct enc_char;
    struct enc_float;
    struct enc_double;
    /************************************************************************************/

    /************************************************************************************/
    /* DO NOT MODIFY THESE VALUES                                                       */
    /* USED FOR TAINT TRACKING FOR PIN                                                  */
    /* OTHERWISE UNINITIALIZED VALUES WILL GO UNTRACKED/UNTAINTED                       */
    /************************************************************************************/
    /* Taint markers. Integer and bool types use integer-typed markers so that
       marking a value as encrypted (constructors, comparisons, CMOV) or decrypting
       it (decValue) stays in integer instructions. With the double-typed markers,
       `marker + v` converts v through double: extra floating-point instructions on
       encrypted data (each charged as a hashed operation in the timing model, unlike
       the single instruction the Dash ISA specifies) and lost precision above 2^53.
       Float and double types keep the double markers. */
    double const volatile global_zero __attribute__((__section__("ciphertexts"))) = 0;
    uint64_t const volatile unsigned_global_zero __attribute__((__section__("ciphertexts"))) = 0;
    int64_t const volatile signed_global_zero __attribute__((__section__("ciphertexts"))) = 0;

    /* Non-short-circuit logical AND/OR for encrypted booleans. C++'s && and || only
       evaluate their right side when needed, which compilers implement as a branch on
       the (secret) left side. Here both sides are always evaluated: each is converted
       to bool and passed through an empty asm barrier (emits no instructions), then
       combined with bitwise & or |, which compile without branches. */
    static inline __attribute__((always_inline)) bool ct_and(bool a, bool b)
    {
        __asm__ __volatile__("" : "+r"(a), "+r"(b));
        return a & b;
    }
    static inline __attribute__((always_inline)) bool ct_or(bool a, bool b)
    {
        __asm__ __volatile__("" : "+r"(a), "+r"(b));
        return a | b;
    }
    double const volatile global_untaint __attribute__((__section__("plaintexts"))) = 0;
    uint64_t const volatile unsigned_global_untaint __attribute__((__section__("plaintexts"))) = 0;
    int64_t const volatile signed_global_untaint __attribute__((__section__("plaintexts"))) = 0;

    // inline void log(std::string warn) { std::cout << warn; }
    inline void log(std::string warn) { return; }
    /************************************************************************************/

    // Primitive C++ Data Types
    // IMPORTANT NOTE: defining the assignment operator for encrypted types causes issues when casting which is why they are commented out since the compiler handles it implicitly.
    /************************************************************************************/
    /*  · Boolean
            Keyword: bool
            A logical value representing true or false.
    */
    /*  · Character
            Keyword: char
            Character values in the range [-128, 127] or [0, 255]. Represented by 1 byte
            of memory on an unaltered machine.
    */
    /*  · Integer
            Keyword: int
            Integer values in the range [-2,147,483,648 : 2,147,483,647]. Represented by
            4 bytes of memory on an unaltered machine.
    */
    /*  · Floating Point
            Keyword: float
            Single precision floating point values or decimal values. Represented by
            4 bytes of memory on an unaltered machine.
    */
    /*  · Double Floating Point
            Keyword: double
            Double precision floating point values or decimal values. Represented by
            8 bytes of memory on an unaltered machine.
    */
    /*  · Valueless or Void: NOT SUPPORTED
            Keyword: void
            A valueless entity.
    */
    /*  - Wide Character: NOT SUPPORTED
            Keyword: wchar_t
            A character data type that is larger in size. Represented by 2 or 4 bytes
            on an unaltered machine.
    */
    /************************************************************************************/

    // ENCRYPTED Primitive C++ Data Types
    /************************************************************************************/
    /*****************************************************************************/
    /*  · Encrypted Boolean
            Keyword: enc_bool
    */
    typedef struct enc_bool
    {
    protected:
        bool value;
        std::aligned_storage<15, 1>::type aligned_data;
        /*******************************/
        /*** Equality & Constructors ***/
    public:
        inline enc_bool() __attribute__((always_inline)) { value = unsigned_global_zero; }
        inline enc_bool(bool v) __attribute__((always_inline)) { value = unsigned_global_zero + v; }

    protected:
        inline enc_bool(bool v, uint64_t p) __attribute__((always_inline)) { value = v; } // INTERNAL INIT ASSUMES INPUT IS TAINTED REGISTER
    public:
        // inline enc_bool operator=(bool v) __attribute__((always_inline))
        // {
        //     value = global_zero + v;
        //     return *this;
        // }
        /****************************/
        /*** One-Input Operations ***/
        inline friend enc_bool operator!(enc_bool b1) __attribute__((always_inline)) { return enc_bool(!b1.value, 0); }
        /****************************/
        /*** Two-Input Operations ***/
        // Logic, Enc-Enc Op
        inline friend enc_bool operator&&(enc_bool b1, enc_bool b2) __attribute__((always_inline)) { return enc_bool(ct_and(b1.value, b2.value), 0); }
        inline friend enc_bool operator||(enc_bool b1, enc_bool b2) __attribute__((always_inline)) { return enc_bool(ct_or(b1.value, b2.value), 0); }
        inline friend enc_bool operator==(enc_bool b1, enc_bool b2) __attribute__((always_inline)) { return enc_bool(b1.value == b2.value, 0); }
        inline friend enc_bool operator!=(enc_bool b1, enc_bool b2) __attribute__((always_inline)) { return enc_bool(b1.value != b2.value, 0); }
        // Logic, Enc-Plaintext Op
        inline friend enc_bool operator&&(enc_bool b1, bool b2) __attribute__((always_inline)) { return enc_bool(ct_and(b1.value, b2), 0); }
        inline friend enc_bool operator||(enc_bool b1, bool b2) __attribute__((always_inline)) { return enc_bool(ct_or(b1.value, b2), 0); }
        inline friend enc_bool operator==(enc_bool b1, bool b2) __attribute__((always_inline)) { return enc_bool(b1.value == b2, 0); }
        inline friend enc_bool operator!=(enc_bool b1, bool b2) __attribute__((always_inline)) { return enc_bool(b1.value != b2, 0); }
        // Logic, Plaintext-Enc Op
        inline friend enc_bool operator&&(bool b1, enc_bool b2) __attribute__((always_inline)) { return enc_bool(ct_and(b1, b2.value), 0); }
        inline friend enc_bool operator||(bool b1, enc_bool b2) __attribute__((always_inline)) { return enc_bool(ct_or(b1, b2.value), 0); }
        inline friend enc_bool operator==(bool b1, enc_bool b2) __attribute__((always_inline)) { return enc_bool(b1 == b2.value, 0); }
        inline friend enc_bool operator!=(bool b1, enc_bool b2) __attribute__((always_inline)) { return enc_bool(b1 != b2.value, 0); }
        // Bitwise, Enc-Enc Op
        inline friend enc_bool operator&(enc_bool b1, enc_bool b2) __attribute__((always_inline)) { return enc_bool(b1.value & b2.value, 0); }
        inline friend enc_bool operator|(enc_bool b1, enc_bool b2) __attribute__((always_inline)) { return enc_bool(b1.value | b2.value, 0); }
        // Bitwise, Enc-Plaintext Op
        inline friend enc_bool operator&(enc_bool b1, bool b2) __attribute__((always_inline)) { return enc_bool(b1.value & b2, 0); }
        inline friend enc_bool operator|(enc_bool b1, bool b2) __attribute__((always_inline)) { return enc_bool(b1.value | b2, 0); }
        // Bitwise, Plaintext-Enc Op
        inline friend enc_bool operator&(bool b1, enc_bool b2) __attribute__((always_inline)) { return enc_bool(b1 & b2.value, 0); }
        inline friend enc_bool operator|(bool b1, enc_bool b2) __attribute__((always_inline)) { return enc_bool(b1 | b2.value, 0); }
        /******************************/
        /*** Three-Input Operations ***/
        inline friend enc_bool CMOV(enc_bool cond, enc_bool v_true, enc_bool v_false) __attribute__((always_inline))
        {
            uint16_t result;
            __asm__ __volatile__(
                "test   %1, %1;"
                "cmovz  %3, %0;" // zero flag cleared?
                "cmovnz %2, %0;" // zero flag not cleared?
                : "=r"(result)
                : "r"(cond.value), "r"((uint16_t)v_true.value), "r"((uint16_t)v_false.value)
                : "cc");
            return enc_bool(result);
        }
        inline friend enc_bool CMOV(enc_bool cond, bool v_true, enc_bool v_false) __attribute__((always_inline))
        {
            uint16_t result;
            __asm__ __volatile__(
                "test   %1, %1;"
                "cmovz  %3, %0;" // zero flag cleared?
                "cmovnz %2, %0;" // zero flag not cleared?
                : "=r"(result)
                : "r"(cond.value), "r"((uint16_t)v_true), "r"((uint16_t)v_false.value)
                : "cc");
            return enc_bool(result);
        }
        /********************/
        /*** Type Casting ***/
        operator bool() const
        {
            log("EXTERNAL CAST TO BOOL\n");
            abort();
        }
        operator char() const
        {
            log("EXTERNAL CAST TO CHAR\n");
            abort();
        }
        operator int() const
        {
            log("EXTERNAL CAST TO INT\n");
            abort();
        }
        operator unsigned int() const
        {
            log("EXTERNAL CAST TO UNSIGNED INT\n");
            abort();
        }
        operator long() const
        {
            log("EXTERNAL CAST TO LONG\n");
            abort();
        }
        operator unsigned long() const
        {
            log("EXTERNAL CAST TO UNSIGNED LONG\n");
            abort();
        }
        operator double() const
        {
            log("EXTERNAL CAST TO DOUBLE\n");
            abort();
        }
        operator float() const
        {
            log("EXTERNAL CAST TO FLOAT\n");
            abort();
        }
        operator enc_int();
        operator enc_uint64();

        /*******************************/
        /*** Get/Set Helper Functions ***/
        inline bool getValue() __attribute__((always_inline))
        { /*log("EXTERNAL CALL TO UNSAFE VALUE ACCESS\n");*/
            return value;
        }
        inline bool decValue() __attribute__((always_inline))
        {
            return value + unsigned_global_untaint;
        }
    } enc_bool;
    /*****************************************************************************/

    /*****************************************************************************/
    /*  · Encrypted Integer
            Keyword: enc_int
   */
    typedef struct enc_int
    {
    protected:
        int value;
        std::aligned_storage<12, 4>::type aligned_data;

        /*******************************/
        /*** Equality & Constructors ***/
    public:
        inline enc_int() __attribute__((always_inline)) { value = signed_global_zero; }
        inline enc_int(int v) __attribute__((always_inline)) { value = signed_global_zero + v; }

    protected:
        inline enc_int(int v, uint64_t p) __attribute__((always_inline)) { value = v; } // INTERNAL INIT ASSUMES INPUT IS TAINTED REGISTER
    public:
        // inline enc_int operator=(int v) __attribute__((always_inline))
        // {
        //     value = global_zero + v;
        //     return *this;
        // }
        // inline enc_int operator=(enc_double v);
        /*****************************/
        /*** Zero-Input Operations ***/
        inline enc_int operator++() __attribute__((always_inline))
        {
            enc_int ret = 0;
            ret.value = ++value;
            return ret;
        }
        inline enc_int operator++(int) __attribute__((always_inline))
        {
            enc_int ret = 0;
            ret.value = value++;
            return ret;
        }
        inline enc_int operator-() __attribute__((always_inline))
        {
            enc_int ret = -value;
            return ret;
        }
        /****************************/
        /*** One-Input Operations ***/
        inline enc_int operator+=(enc_int rhs) __attribute__((always_inline))
        {
            int ret = value + rhs.value;
            this->value = ret;
            return *this;
        }
        inline enc_int operator+=(const int &rhs) __attribute__((always_inline))
        {
            int ret = value + rhs;
            this->value = ret;
            return *this;
        }
        inline enc_int operator-=(const int &rhs) __attribute__((always_inline))
        {
            int ret = value - rhs;
            this->value = ret;
            return *this;
        }
        inline enc_int operator&=(const int &rhs) __attribute__((always_inline))
        {
            int ret = value & rhs;
            this->value = ret;
            return *this;
        }
        inline enc_int operator/=(const int &rhs) __attribute__((always_inline))
        {
            int ret = value / rhs;
            this->value = ret;
            return *this;
        }
        /****************************/
        // Arithmetic, Enc-Enc Op
        inline friend enc_int operator+(enc_int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_int(lhs.value + rhs.value, 0); }
        inline friend enc_int operator-(enc_int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_int(lhs.value - rhs.value, 0); }
        inline friend enc_int operator*(enc_int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_int(lhs.value * rhs.value, 0); }
        inline friend enc_int operator/(enc_int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_int(lhs.value / rhs.value, 0); }
        inline friend enc_int operator%(enc_int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_int(lhs.value % rhs.value, 0); }
        // Arithmetic, Enc-Plaintext Op
        inline friend enc_int operator+(enc_int lhs, int rhs) __attribute__((always_inline)) { return enc_int(lhs.value + rhs, 0); }
        inline friend enc_int operator-(enc_int lhs, int rhs) __attribute__((always_inline)) { return enc_int(lhs.value - rhs, 0); }
        inline friend enc_int operator*(enc_int lhs, int rhs) __attribute__((always_inline)) { return enc_int(lhs.value * rhs, 0); }
        inline friend enc_int operator/(enc_int lhs, int rhs) __attribute__((always_inline)) { return enc_int(lhs.value / rhs, 0); }
        inline friend enc_int operator%(enc_int lhs, int rhs) __attribute__((always_inline)) { return enc_int(lhs.value % rhs, 0); }
        // Arithmetic, Plaintext-Enc Op
        inline friend enc_int operator+(int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_int(lhs + rhs.value, 0); }
        inline friend enc_int operator-(int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_int(lhs - rhs.value, 0); }
        inline friend enc_int operator*(int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_int(lhs * rhs.value, 0); }
        inline friend enc_int operator/(int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_int(lhs / rhs.value, 0); }
        inline friend enc_int operator%(int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_int(lhs % rhs.value, 0); }
        // Logic, Enc-Enc Op
        inline friend enc_bool operator==(enc_int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_bool(lhs.value == rhs.value); }
        inline friend enc_bool operator!=(enc_int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_bool(lhs.value != rhs.value); }
        inline friend enc_bool operator<(enc_int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_bool(lhs.value < rhs.value); }
        inline friend enc_bool operator<=(enc_int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_bool(lhs.value <= rhs.value); }
        inline friend enc_bool operator>(enc_int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_bool(lhs.value > rhs.value); }
        inline friend enc_bool operator>=(enc_int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_bool(lhs.value >= rhs.value); }
        inline friend enc_bool operator&&(enc_int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_bool(ct_and(lhs.value, rhs.value)); }
        inline friend enc_bool operator||(enc_int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_bool(ct_or(lhs.value, rhs.value)); }
        // Logic, Enc-Plaintext Op
        inline friend enc_bool operator==(enc_int lhs, int rhs) __attribute__((always_inline)) { return enc_bool(lhs.value == rhs); }
        inline friend enc_bool operator!=(enc_int lhs, int rhs) __attribute__((always_inline)) { return enc_bool(lhs.value != rhs); }
        inline friend enc_bool operator<(enc_int lhs, int rhs) __attribute__((always_inline)) { return enc_bool(lhs.value < rhs); }
        inline friend enc_bool operator<=(enc_int lhs, int rhs) __attribute__((always_inline)) { return enc_bool(lhs.value <= rhs); }
        inline friend enc_bool operator>(enc_int lhs, int rhs) __attribute__((always_inline)) { return enc_bool(lhs.value > rhs); }
        inline friend enc_bool operator>=(enc_int lhs, int rhs) __attribute__((always_inline)) { return enc_bool(lhs.value >= rhs); }
        inline friend enc_bool operator&&(enc_int lhs, int rhs) __attribute__((always_inline)) { return enc_bool(ct_and(lhs.value, rhs)); }
        inline friend enc_bool operator||(enc_int lhs, int rhs) __attribute__((always_inline)) { return enc_bool(ct_or(lhs.value, rhs)); }
        // Logic, Plaintext-Enc Op
        inline friend enc_bool operator==(int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_bool(lhs == rhs.value); }
        inline friend enc_bool operator!=(int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_bool(lhs != rhs.value); }
        inline friend enc_bool operator<(int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_bool(lhs < rhs.value); }
        inline friend enc_bool operator<=(int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_bool(lhs <= rhs.value); }
        inline friend enc_bool operator>(int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_bool(lhs > rhs.value); }
        inline friend enc_bool operator>=(int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_bool(lhs >= rhs.value); }
        inline friend enc_bool operator&&(int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_bool(ct_and(lhs, rhs.value)); }
        inline friend enc_bool operator||(int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_bool(ct_or(lhs, rhs.value)); }
        // Bitwise, Enc-Enc Op
        inline friend enc_int operator<<(enc_int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_int(lhs.value << rhs.value); }
        inline friend enc_int operator>>(enc_int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_int(lhs.value >> rhs.value); }
        inline friend enc_int operator|(enc_int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_int(lhs.value | rhs.value); }
        inline friend enc_int operator&(enc_int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_int(lhs.value & rhs.value); }
        // Bitwise, Enc-Plaintext Op
        inline friend enc_int operator<<(enc_int lhs, int rhs) __attribute__((always_inline)) { return enc_int(lhs.value << rhs); }
        inline friend enc_int operator>>(enc_int lhs, int rhs) __attribute__((always_inline)) { return enc_int(lhs.value >> rhs); }
        inline friend enc_int operator|(enc_int lhs, int rhs) __attribute__((always_inline)) { return enc_int(lhs.value | rhs); }
        inline friend enc_int operator&(enc_int lhs, int rhs) __attribute__((always_inline)) { return enc_int(lhs.value & rhs); }
        // Bitwise, Plaintext-Enc Op
        inline friend enc_int operator<<(int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_int(lhs << rhs.value); }
        inline friend enc_int operator>>(int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_int(lhs >> rhs.value); }
        inline friend enc_int operator|(int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_int(lhs | rhs.value); }
        inline friend enc_int operator&(int lhs, enc_int rhs) __attribute__((always_inline)) { return enc_int(lhs & rhs.value); }
        /******************************/
        /*** Three-Input Operations ***/
        inline friend enc_int CMOV(enc_bool cond, enc_int v_true, enc_int v_false) __attribute__((always_inline))
        {
            int result;
            __asm__ __volatile__(
                "test   %1, %1;"
                "cmovz  %3, %0;" // zero flag cleared?
                "cmovnz %2, %0;" // zero flag not cleared?
                : "=r"(result)
                : "r"(cond.getValue()), "r"(v_true.value), "r"(v_false.value)
                : "cc");
            return enc_int(result);
        }
        inline friend enc_int CMOV(enc_bool cond, int v_true, enc_int v_false) __attribute__((always_inline))
        {
            int result;
            __asm__ __volatile__(
                "test   %1, %1;"
                "cmovz  %3, %0;" // zero flag cleared?
                "cmovnz %2, %0;" // zero flag not cleared?
                : "=r"(result)
                : "r"(cond.getValue()), "r"(v_true), "r"(v_false.value)
                : "cc");
            return enc_int(result);
        }
        /********************/
        /*** Type Casting ***/
        operator bool() const
        {
            log("EXTERNAL CAST TO BOOL\n");
            abort();
        }
        operator char() const
        {
            log("EXTERNAL CAST TO CHAR\n");
            abort();
        }
        operator int() const
        {
            log("EXTERNAL CAST TO INT\n");
            abort();
        }
        operator unsigned int() const
        {
            log("EXTERNAL CAST TO UNSIGNED INT\n");
            abort();
        }
        operator long() const
        {
            log("EXTERNAL CAST TO LONG\n");
            abort();
        }
        operator unsigned long() const
        {
            log("EXTERNAL CAST TO UNSIGNED LONG\n");
            abort();
        }
        operator double() const
        {
            log("EXTERNAL CAST TO DOUBLE\n");
            abort();
        }
        operator float() const
        {
            log("EXTERNAL CAST TO FLOAT\n");
            abort();
        }
        operator enc_double();
        operator enc_float();
        operator enc_uint32();
        operator enc_uint64();
        operator enc_long();
        operator enc_ulong();
        /*************/
        /*** Math ***/
        // N/A
        /********************************/
        /*** Get/Set Helper Functions ***/
        inline int getValue() __attribute__((always_inline))
        { /*log("EXTERNAL CALL TO UNSAFE VALUE ACCESS\n");*/
            return value;
        }
        inline int decValue() __attribute__((always_inline))
        {
            return value + signed_global_untaint;
        }
    } enc_int;
    /*****************************************************************************/

    /*****************************************************************************/
    /*  · Encrypted Long
            Keyword: enc_long
    */
    typedef struct enc_long
    {
    protected:
        // sizeof(long) = 8 bytes
        long value;
        std::aligned_storage<8, 8>::type aligned_data;

        /*******************************/
        /*** Equality & Constructors ***/
    public:
        inline enc_long() __attribute__((always_inline)) { value = signed_global_zero; }
        inline enc_long(long v) __attribute__((always_inline)) { value = signed_global_zero + v; }

    protected:
        inline enc_long(long v, uint64_t p) __attribute__((always_inline)) { value = v; } // INTERNAL INIT ASSUMES INPUT IS TAINTED REGISTER
    public:
        // inline enc_long operator=(long v) __attribute__((always_inline))
        // {
        //     value = global_zero + v;
        //     return *this;
        // }
        /*****************************/
        /*** Zero-Input Operations ***/
        inline enc_long operator++() __attribute__((always_inline))
        {
            enc_long ret = 0;
            ret.value = ++value;
            return ret;
        }
        inline enc_long operator++(int) __attribute__((always_inline))
        {
            enc_long ret = 0;
            ret.value = value++;
            return ret;
        }
        inline enc_long operator-() __attribute__((always_inline))
        {
            enc_long ret = -value;
            return ret;
        }
        /****************************/
        /*** One-Input Operations ***/
        inline enc_long operator+=(const int &rhs) __attribute__((always_inline))
        {
            long ret = value + rhs;
            this->value = ret;
            return *this;
        }
        inline enc_long operator+=(const long &rhs) __attribute__((always_inline))
        {
            long ret = value + rhs;
            this->value = ret;
            return *this;
        }
        inline enc_long operator-=(const long &rhs) __attribute__((always_inline))
        {
            long ret = value - rhs;
            this->value = ret;
            return *this;
        }
        inline enc_long operator&=(const long &rhs) __attribute__((always_inline))
        {
            long ret = value & rhs;
            this->value = ret;
            return *this;
        }
        inline enc_long operator/=(const long &rhs) __attribute__((always_inline))
        {
            long ret = value / rhs;
            this->value = ret;
            return *this;
        }

        /****************************/
        /*** Two-Input Operations ***/
        // Arithmetic, Enc-Enc Op
        inline friend enc_long operator+(enc_long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_long(lhs.value + rhs.value, 0); }
        inline friend enc_long operator-(enc_long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_long(lhs.value - rhs.value, 0); }
        inline friend enc_long operator*(enc_long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_long(lhs.value * rhs.value, 0); }
        inline friend enc_long operator/(enc_long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_long(lhs.value / rhs.value, 0); }
        inline friend enc_long operator%(enc_long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_long(lhs.value % rhs.value, 0); }
        // Arithmetic, Enc-Plaintext Op
        inline friend enc_long operator+(enc_long lhs, long rhs) __attribute__((always_inline)) { return enc_long(lhs.value + rhs, 0); }
        inline friend enc_long operator-(enc_long lhs, long rhs) __attribute__((always_inline)) { return enc_long(lhs.value - rhs, 0); }
        inline friend enc_long operator*(enc_long lhs, long rhs) __attribute__((always_inline)) { return enc_long(lhs.value * rhs, 0); }
        inline friend enc_long operator/(enc_long lhs, long rhs) __attribute__((always_inline)) { return enc_long(lhs.value / rhs, 0); }
        inline friend enc_long operator%(enc_long lhs, long rhs) __attribute__((always_inline)) { return enc_long(lhs.value % rhs, 0); }
        inline friend enc_long operator+(enc_long lhs, int rhs) __attribute__((always_inline)) { return enc_long(lhs.value + rhs, 0); }
        inline friend enc_long operator-(enc_long lhs, int rhs) __attribute__((always_inline)) { return enc_long(lhs.value - rhs, 0); }
        inline friend enc_long operator*(enc_long lhs, int rhs) __attribute__((always_inline)) { return enc_long(lhs.value * rhs, 0); }
        inline friend enc_long operator/(enc_long lhs, int rhs) __attribute__((always_inline)) { return enc_long(lhs.value / rhs, 0); }
        inline friend enc_long operator%(enc_long lhs, int rhs) __attribute__((always_inline)) { return enc_long(lhs.value % rhs, 0); }
        // Arithmetic, Plaintext-Enc Op
        inline friend enc_long operator+(long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_long(lhs + rhs.value, 0); }
        inline friend enc_long operator-(long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_long(lhs - rhs.value, 0); }
        inline friend enc_long operator*(long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_long(lhs * rhs.value, 0); }
        inline friend enc_long operator/(long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_long(lhs / rhs.value, 0); }
        inline friend enc_long operator%(long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_long(lhs % rhs.value, 0); }
        // Logic, Enc-Enc Op
        inline friend enc_bool operator==(enc_long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_bool(lhs.value == rhs.value); }
        inline friend enc_bool operator!=(enc_long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_bool(lhs.value != rhs.value); }
        inline friend enc_bool operator<(enc_long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_bool(lhs.value < rhs.value); }
        inline friend enc_bool operator<=(enc_long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_bool(lhs.value <= rhs.value); }
        inline friend enc_bool operator>(enc_long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_bool(lhs.value > rhs.value); }
        inline friend enc_bool operator>=(enc_long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_bool(lhs.value >= rhs.value); }
        inline friend enc_bool operator&&(enc_long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_bool(ct_and(lhs.value, rhs.value)); }
        inline friend enc_bool operator||(enc_long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_bool(ct_or(lhs.value, rhs.value)); }
        // Logic, Enc-Plaintext Op
        inline friend enc_bool operator==(enc_long lhs, long rhs) __attribute__((always_inline)) { return enc_bool(lhs.value == rhs); }
        inline friend enc_bool operator!=(enc_long lhs, long rhs) __attribute__((always_inline)) { return enc_bool(lhs.value != rhs); }
        inline friend enc_bool operator<(enc_long lhs, long rhs) __attribute__((always_inline)) { return enc_bool(lhs.value < rhs); }
        inline friend enc_bool operator<=(enc_long lhs, long rhs) __attribute__((always_inline)) { return enc_bool(lhs.value <= rhs); }
        inline friend enc_bool operator>(enc_long lhs, long rhs) __attribute__((always_inline)) { return enc_bool(lhs.value > rhs); }
        inline friend enc_bool operator>=(enc_long lhs, long rhs) __attribute__((always_inline)) { return enc_bool(lhs.value >= rhs); }
        inline friend enc_bool operator&&(enc_long lhs, long rhs) __attribute__((always_inline)) { return enc_bool(ct_and(lhs.value, rhs)); }
        inline friend enc_bool operator||(enc_long lhs, long rhs) __attribute__((always_inline)) { return enc_bool(ct_or(lhs.value, rhs)); }
        // Logic, Plaintext-Enc Op
        inline friend enc_bool operator==(long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_bool(lhs == rhs.value); }
        inline friend enc_bool operator!=(long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_bool(lhs != rhs.value); }
        inline friend enc_bool operator<(long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_bool(lhs < rhs.value); }
        inline friend enc_bool operator<=(long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_bool(lhs <= rhs.value); }
        inline friend enc_bool operator>(long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_bool(lhs > rhs.value); }
        inline friend enc_bool operator>=(long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_bool(lhs >= rhs.value); }
        inline friend enc_bool operator&&(long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_bool(ct_and(lhs, rhs.value)); }
        inline friend enc_bool operator||(long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_bool(ct_or(lhs, rhs.value)); }
        // Bitwise, Enc-Enc Op
        inline friend enc_long operator<<(enc_long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_long(lhs.value << rhs.value, 0); }
        inline friend enc_long operator>>(enc_long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_long(lhs.value >> rhs.value, 0); }
        inline friend enc_long operator|(enc_long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_long(lhs.value | rhs.value, 0); }
        inline friend enc_long operator&(enc_long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_long(lhs.value & rhs.value, 0); }
        // Bitwise, Enc-Plaintext Op
        inline friend enc_long operator<<(enc_long lhs, long rhs) __attribute__((always_inline)) { return enc_long(lhs.value << rhs, 0); }
        inline friend enc_long operator>>(enc_long lhs, long rhs) __attribute__((always_inline)) { return enc_long(lhs.value >> rhs, 0); }
        inline friend enc_long operator>>(enc_long lhs, int rhs) __attribute__((always_inline)) { return enc_long(lhs.value >> rhs, 0); }
        inline friend enc_long operator|(enc_long lhs, long rhs) __attribute__((always_inline)) { return enc_long(lhs.value | rhs, 0); }
        inline friend enc_long operator&(enc_long lhs, long rhs) __attribute__((always_inline)) { return enc_long(lhs.value & rhs, 0); }
        // Bitwise, Plaintext-Enlongp
        inline friend enc_long operator<<(long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_long(lhs << rhs.value, 0); }
        inline friend enc_long operator>>(long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_long(lhs >> rhs.value, 0); }
        inline friend enc_long operator|(long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_long(lhs | rhs.value, 0); }
        inline friend enc_long operator&(long lhs, enc_long rhs) __attribute__((always_inline)) { return enc_long(lhs & rhs.value, 0); }
        /******************************/
        /*** Three-Input Operations ***/
        inline friend enc_long CMOV(enc_bool cond, enc_long v_true, enc_long v_false) __attribute__((always_inline))
        {
            long result;
            __asm__ __volatile__(
                "test   %1, %1;"
                "cmovz  %3, %0;" // zero flag cleared?
                "cmovnz %2, %0;" // zero flag not cleared?
                : "=r"(result)
                : "r"(cond.getValue()), "r"(v_true.value), "r"(v_false.value)
                : "cc");
            return enc_long(result);
        }
        /********************/
        /*** Type Casting ***/
        operator bool() const
        {
            log("EXTERNAL CAST TO BOOL\n");
            abort();
        }
        operator char() const
        {
            log("EXTERNAL CAST TO CHAR\n");
            abort();
        }
        operator int() const
        {
            log("EXTERNAL CAST TO INT\n");
            abort();
        }
        operator unsigned int() const
        {
            log("EXTERNAL CAST TO UNSIGNED INT\n");
            abort();
        }
        operator long() const
        {
            log("EXTERNAL CAST TO LONG\n");
            abort();
        }
        operator unsigned long() const
        {
            log("EXTERNAL CAST TO UNSIGNED LONG\n");
            abort();
        }
        operator double() const
        {
            log("EXTERNAL CAST TO DOUBLE\n");
            abort();
        }
        operator float() const
        {
            log("EXTERNAL CAST TO FLOAT\n");
            abort();
        }
        operator enc_double();
        operator enc_float();
        operator enc_int();
        operator enc_uint32();
        operator enc_uint64();
        operator enc_ulong();
        /*************/
        /*** Math ***/
        // N/A
        /********************************/
        /*** Get/Set Helper Functions ***/
        inline long getValue() __attribute__((always_inline))
        { /*log("EXTERNAL CALL TO UNSAFE VALUE ACCESS\n");*/
            return value;
        }
        inline long decValue() __attribute__((always_inline))
        {
            return value + signed_global_untaint;
        }
    } enc_long;
    /************************************************************************************/

    /*****************************************************************************/
    /*  · Encrypted Unsigned Long
            Keyword: enc_ulong
    */
    typedef struct enc_ulong
    {
    protected:
        // sizeof(unsigned long) = 8 bytes
        unsigned long value;
        std::aligned_storage<8, 8>::type aligned_data;

        /*******************************/
        /*** Equality & Constructors ***/
    public:
        inline enc_ulong() __attribute__((always_inline)) { value = unsigned_global_zero; }
        inline enc_ulong(unsigned long v) __attribute__((always_inline)) { value = unsigned_global_zero + v; }

    protected:
        inline enc_ulong(unsigned long v, uint64_t p) __attribute__((always_inline)) { value = v; } // INTERNAL INIT ASSUMES INPUT IS TAINTED REGISTER
    public:
        // inline enc_ulong operator=(unsigned long v) __attribute__((always_inline))
        // {
        //     value = global_zero + v;
        //     return *this;
        // }
        /*****************************/
        /*** Zero-Input Operations ***/
        inline enc_ulong operator++() __attribute__((always_inline))
        {
            enc_ulong ret = 0;
            ret.value = ++value;
            return ret;
        }
        inline enc_ulong operator++(int) __attribute__((always_inline))
        {
            enc_ulong ret = 0;
            ret.value = value++;
            return ret;
        }
        inline enc_ulong operator-() __attribute__((always_inline))
        {
            enc_ulong ret = -value;
            return ret;
        }
        /****************************/
        /*** One-Input Operations ***/
        inline enc_ulong operator+=(const unsigned long &rhs) __attribute__((always_inline))
        {
            unsigned long ret = value + rhs;
            this->value = ret;
            return *this;
        }
        inline enc_ulong operator-=(const unsigned long &rhs) __attribute__((always_inline))
        {
            unsigned long ret = value - rhs;
            this->value = ret;
            return *this;
        }
        inline enc_ulong operator&=(const unsigned long &rhs) __attribute__((always_inline))
        {
            unsigned long ret = value & rhs;
            this->value = ret;
            return *this;
        }
        inline enc_ulong operator/=(const unsigned long &rhs) __attribute__((always_inline))
        {
            unsigned long ret = value / rhs;
            this->value = ret;
            return *this;
        }
        /****************************/
        /*** Two-Input Operations ***/
        // Arithmetic, Enc-Enc Op
        inline friend enc_ulong operator+(enc_ulong lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value + rhs.value, 0); }
        inline friend enc_ulong operator-(enc_ulong lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value - rhs.value, 0); }
        inline friend enc_ulong operator*(enc_ulong lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value * rhs.value, 0); }
        inline friend enc_ulong operator/(enc_ulong lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value / rhs.value, 0); }
        inline friend enc_ulong operator%(enc_ulong lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value % rhs.value, 0); }
        // Arithmetic, Enc-Plaintext Op
        inline friend enc_ulong operator+(enc_ulong lhs, unsigned long rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value + rhs, 0); }
        inline friend enc_ulong operator-(enc_ulong lhs, unsigned long rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value - rhs, 0); }
        inline friend enc_ulong operator*(enc_ulong lhs, unsigned long rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value * rhs, 0); }
        inline friend enc_ulong operator/(enc_ulong lhs, unsigned long rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value / rhs, 0); }
        inline friend enc_ulong operator%(enc_ulong lhs, unsigned long rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value % rhs, 0); }
        inline friend enc_ulong operator+(enc_ulong lhs, int rhs) __attribute__((always_inline)) { return enc_ulong((int)lhs.value + rhs, 0); }
        inline friend enc_ulong operator-(enc_ulong lhs, int rhs) __attribute__((always_inline)) { return enc_ulong((int)lhs.value - rhs, 0); }
        inline friend enc_ulong operator*(enc_ulong lhs, int rhs) __attribute__((always_inline)) { return enc_ulong((int)lhs.value * rhs, 0); }
        inline friend enc_ulong operator/(enc_ulong lhs, int rhs) __attribute__((always_inline)) { return enc_ulong((int)lhs.value / rhs, 0); }
        inline friend enc_ulong operator%(enc_ulong lhs, int rhs) __attribute__((always_inline)) { return enc_ulong((int)lhs.value % rhs, 0); }
        // Arithmetic, Plaintext-Enc Op
        inline friend enc_ulong operator+(unsigned long lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_ulong(lhs + rhs.value, 0); }
        inline friend enc_ulong operator-(unsigned long lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_ulong(lhs - rhs.value, 0); }
        inline friend enc_ulong operator*(unsigned long lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_ulong(lhs * rhs.value, 0); }
        inline friend enc_ulong operator/(unsigned long lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_ulong(lhs / rhs.value, 0); }
        inline friend enc_ulong operator%(unsigned long lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_ulong(lhs % rhs.value, 0); }
        // Logic, Enc-Enc Op
        inline friend enc_bool operator==(enc_ulong lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_bool(lhs.value == rhs.value); }
        inline friend enc_bool operator!=(enc_ulong lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_bool(lhs.value != rhs.value); }
        inline friend enc_bool operator<(enc_ulong lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_bool(lhs.value < rhs.value); }
        inline friend enc_bool operator<=(enc_ulong lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_bool(lhs.value <= rhs.value); }
        inline friend enc_bool operator>(enc_ulong lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_bool(lhs.value > rhs.value); }
        inline friend enc_bool operator>=(enc_ulong lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_bool(lhs.value >= rhs.value); }
        inline friend enc_bool operator&&(enc_ulong lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_bool(ct_and(lhs.value, rhs.value)); }
        inline friend enc_bool operator||(enc_ulong lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_bool(ct_or(lhs.value, rhs.value)); }
        // Logic, Enc-Plaintext Op
        inline friend enc_bool operator==(enc_ulong lhs, unsigned long rhs) __attribute__((always_inline)) { return enc_bool(lhs.value == rhs); }
        inline friend enc_bool operator!=(enc_ulong lhs, unsigned long rhs) __attribute__((always_inline)) { return enc_bool(lhs.value != rhs); }
        inline friend enc_bool operator<(enc_ulong lhs, unsigned long rhs) __attribute__((always_inline)) { return enc_bool(lhs.value < rhs); }
        inline friend enc_bool operator<=(enc_ulong lhs, unsigned long rhs) __attribute__((always_inline)) { return enc_bool(lhs.value <= rhs); }
        inline friend enc_bool operator>(enc_ulong lhs, unsigned long rhs) __attribute__((always_inline)) { return enc_bool(lhs.value > rhs); }
        inline friend enc_bool operator>=(enc_ulong lhs, unsigned long rhs) __attribute__((always_inline)) { return enc_bool(lhs.value >= rhs); }
        inline friend enc_bool operator&&(enc_ulong lhs, unsigned long rhs) __attribute__((always_inline)) { return enc_bool(ct_and(lhs.value, rhs)); }
        inline friend enc_bool operator||(enc_ulong lhs, unsigned long rhs) __attribute__((always_inline)) { return enc_bool(ct_or(lhs.value, rhs)); }
        inline friend enc_bool operator==(enc_ulong lhs, int rhs) __attribute__((always_inline)) { return enc_bool((int)lhs.value == rhs); }
        inline friend enc_bool operator!=(enc_ulong lhs, int rhs) __attribute__((always_inline)) { return enc_bool((int)lhs.value != rhs); }
        inline friend enc_bool operator<(enc_ulong lhs, int rhs) __attribute__((always_inline)) { return enc_bool((int)lhs.value < rhs); }
        inline friend enc_bool operator<=(enc_ulong lhs, int rhs) __attribute__((always_inline)) { return enc_bool((int)lhs.value <= rhs); }
        inline friend enc_bool operator>(enc_ulong lhs, int rhs) __attribute__((always_inline)) { return enc_bool((int)lhs.value > rhs); }
        inline friend enc_bool operator>=(enc_ulong lhs, int rhs) __attribute__((always_inline)) { return enc_bool((int)lhs.value >= rhs); }
        inline friend enc_bool operator&&(enc_ulong lhs, int rhs) __attribute__((always_inline)) { return enc_bool(ct_and((int)lhs.value, rhs)); }
        inline friend enc_bool operator||(enc_ulong lhs, int rhs) __attribute__((always_inline)) { return enc_bool(ct_or((int)lhs.value, rhs)); }
        // Logic, Plaintext-Enc Op
        inline friend enc_bool operator==(unsigned long lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_bool(lhs == rhs.value); }
        inline friend enc_bool operator!=(unsigned long lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_bool(lhs != rhs.value); }
        inline friend enc_bool operator<(unsigned long lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_bool(lhs < rhs.value); }
        inline friend enc_bool operator<=(unsigned long lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_bool(lhs <= rhs.value); }
        inline friend enc_bool operator>(unsigned long lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_bool(lhs > rhs.value); }
        inline friend enc_bool operator>=(unsigned long lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_bool(lhs >= rhs.value); }
        inline friend enc_bool operator&&(unsigned long lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_bool(ct_and(lhs, rhs.value)); }
        inline friend enc_bool operator||(unsigned long lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_bool(ct_or(lhs, rhs.value)); }
        // Bitwise, Enc-Enc Op
        inline friend enc_ulong operator<<(enc_ulong lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value << rhs.value, 0); }
        inline friend enc_ulong operator>>(enc_ulong lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value >> rhs.value, 0); }
        inline friend enc_ulong operator|(enc_ulong lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value | rhs.value, 0); }
        inline friend enc_ulong operator&(enc_ulong lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value & rhs.value, 0); }
        // Bitwise, Enc-Plaintext Op
        inline friend enc_ulong operator<<(enc_ulong lhs, unsigned long rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value << rhs, 0); }
        inline friend enc_ulong operator>>(enc_ulong lhs, unsigned long rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value >> rhs, 0); }
        inline friend enc_ulong operator|(enc_ulong lhs, unsigned long rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value | rhs, 0); }
        inline friend enc_ulong operator&(enc_ulong lhs, unsigned long rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value & rhs, 0); }
        inline friend enc_ulong operator<<(enc_ulong lhs, int rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value << rhs, 0); }
        inline friend enc_ulong operator>>(enc_ulong lhs, int rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value >> rhs, 0); }
        inline friend enc_ulong operator|(enc_ulong lhs, int rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value | rhs, 0); }
        inline friend enc_ulong operator&(enc_ulong lhs, int rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value & rhs, 0); }
        inline friend enc_ulong operator<<(enc_ulong lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value << rhs, 0); }
        inline friend enc_ulong operator>>(enc_ulong lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value >> rhs, 0); }
        inline friend enc_ulong operator|(enc_ulong lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value | rhs, 0); }
        inline friend enc_ulong operator&(enc_ulong lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_ulong(lhs.value & rhs, 0); }
        // Bitwise, Plaintext-Enc Op
        inline friend enc_ulong operator<<(unsigned long lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_ulong(lhs << rhs.value, 0); }
        inline friend enc_ulong operator>>(unsigned long lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_ulong(lhs >> rhs.value, 0); }
        inline friend enc_ulong operator|(unsigned long lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_ulong(lhs | rhs.value, 0); }
        inline friend enc_ulong operator&(unsigned long lhs, enc_ulong rhs) __attribute__((always_inline)) { return enc_ulong(lhs & rhs.value, 0); }
        /******************************/
        /*** Three-Input Operations ***/
        inline friend enc_ulong CMOV(enc_bool cond, enc_ulong v_true, enc_ulong v_false) __attribute__((always_inline))
        {
            unsigned long result;
            __asm__ __volatile__(
                "test   %1, %1;"
                "cmovz  %3, %0;" // zero flag cleared?
                "cmovnz %2, %0;" // zero flag not cleared?
                : "=r"(result)
                : "r"(cond.getValue()), "r"(v_true.value), "r"(v_false.value)
                : "cc");
            return enc_ulong(result);
        }
        /********************/
        /*** Type Casting ***/
        operator bool() const
        {
            log("EXTERNAL CAST TO BOOL\n");
            abort();
        }
        operator char() const
        {
            log("EXTERNAL CAST TO CHAR\n");
            abort();
        }
        operator int() const
        {
            log("EXTERNAL CAST TO INT\n");
            abort();
        }
        operator unsigned int() const
        {
            log("EXTERNAL CAST TO UNSIGNED INT\n");
            abort();
        }
        operator long() const
        {
            log("EXTERNAL CAST TO LONG\n");
            abort();
        }
        operator unsigned long() const
        {
            log("EXTERNAL CAST TO UNSIGNED LONG\n");
            abort();
        }
        operator double() const
        {
            log("EXTERNAL CAST TO DOUBLE\n");
            abort();
        }
        operator float() const
        {
            log("EXTERNAL CAST TO FLOAT\n");
            abort();
        }
        operator enc_double();
        operator enc_float();
        operator enc_int();
        operator enc_uint32();
        operator enc_uint64();
        operator enc_long();
        operator enc_ulong();
        /*************/
        /*** Math ***/
        // N/A
        /********************************/
        /*** Get/Set Helper Functions ***/
        inline unsigned long getValue() __attribute__((always_inline))
        { /*log("EXTERNAL CALL TO UNSAFE VALUE ACCESS\n");*/
            return value;
        }
        inline unsigned long decValue() __attribute__((always_inline))
        {
            return value + unsigned_global_untaint;
        }
    } enc_ulong;
    /************************************************************************************/

    /*****************************************************************************/
    /*  · Encrypted Unsigned Integer
            Keyword: enc_uint64
    */
    typedef struct enc_uint64
    {
    protected:
        uint64_t value;
        std::aligned_storage<8, 8>::type aligned_data;
        /*******************************/
        /*** Equality & Constructors ***/
    public:
        inline enc_uint64() __attribute__((always_inline)) { value = unsigned_global_zero; }
        inline enc_uint64(uint64_t v) __attribute__((always_inline)) { value = unsigned_global_zero + v; }

    protected:
        inline enc_uint64(uint64_t v, uint64_t p) __attribute__((always_inline)) { value = v; } // INTERNAL INIT ASSUMES INPUT IS TAINTED REGISTER
    public:
        // inline enc_uint64 operator=(uint64_t v) __attribute__((always_inline))
        // {
        //     value = global_zero + v;
        //     return *this;
        // }
        /*****************************/
        /*** Zero-Input Operations ***/
        inline enc_uint64 operator++() __attribute__((always_inline))
        {
            enc_uint64 ret = 0;
            ret.value = ++value;
            return ret;
        }
        inline enc_uint64 operator++(int) __attribute__((always_inline))
        {
            enc_uint64 ret = 0;
            ret.value = value++;
            return ret;
        }
        inline enc_uint64 operator-() __attribute__((always_inline))
        {
            enc_uint64 ret = -value;
            return ret;
        }
        /****************************/
        /*** One-Input Operations ***/
        inline enc_uint64 operator+=(const uint64_t &rhs) __attribute__((always_inline))
        {
            uint64_t ret = value + rhs;
            this->value = ret;
            return *this;
        }
        inline enc_uint64 operator-=(const uint64_t &rhs) __attribute__((always_inline))
        {
            uint64_t ret = value - rhs;
            this->value = ret;
            return *this;
        }
        inline enc_uint64 operator&=(const uint64_t &rhs) __attribute__((always_inline))
        {
            uint64_t ret = value & rhs;
            this->value = ret;
            return *this;
        }
        inline enc_uint64 operator/=(const uint64_t &rhs) __attribute__((always_inline))
        {
            uint64_t ret = value / rhs;
            this->value = ret;
            return *this;
        }
        /****************************/
        /*** Two-Input Operations ***/
        // Arithmetic, Enc-Enc Op
        inline friend enc_uint64 operator+(enc_uint64 lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_uint64(lhs.value + rhs.value, 0); }
        inline friend enc_uint64 operator-(enc_uint64 lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_uint64(lhs.value - rhs.value, 0); }
        inline friend enc_uint64 operator*(enc_uint64 lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_uint64(lhs.value * rhs.value, 0); }
        inline friend enc_uint64 operator/(enc_uint64 lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_uint64(lhs.value / rhs.value, 0); }
        inline friend enc_uint64 operator%(enc_uint64 lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_uint64(lhs.value % rhs.value, 0); }
        // Arithmetic, Enc-Plaintext Op
        inline friend enc_uint64 operator+(enc_uint64 lhs, uint64_t rhs) __attribute__((always_inline)) { return enc_uint64(lhs.value + rhs, 0); }
        inline friend enc_uint64 operator-(enc_uint64 lhs, uint64_t rhs) __attribute__((always_inline)) { return enc_uint64(lhs.value - rhs, 0); }
        inline friend enc_uint64 operator*(enc_uint64 lhs, uint64_t rhs) __attribute__((always_inline)) { return enc_uint64(lhs.value * rhs, 0); }
        inline friend enc_uint64 operator/(enc_uint64 lhs, uint64_t rhs) __attribute__((always_inline)) { return enc_uint64(lhs.value / rhs, 0); }
        inline friend enc_uint64 operator%(enc_uint64 lhs, uint64_t rhs) __attribute__((always_inline)) { return enc_uint64(lhs.value % rhs, 0); }
        inline friend enc_uint64 operator+(enc_uint64 lhs, int rhs) __attribute__((always_inline)) { return enc_uint64(lhs.value + rhs, 0); }
        inline friend enc_uint64 operator-(enc_uint64 lhs, int rhs) __attribute__((always_inline)) { return enc_uint64(lhs.value - rhs, 0); }
        inline friend enc_uint64 operator*(enc_uint64 lhs, int rhs) __attribute__((always_inline)) { return enc_uint64(lhs.value * rhs, 0); }
        inline friend enc_uint64 operator/(enc_uint64 lhs, int rhs) __attribute__((always_inline)) { return enc_uint64(lhs.value / rhs, 0); }
        inline friend enc_uint64 operator%(enc_uint64 lhs, int rhs) __attribute__((always_inline)) { return enc_uint64(lhs.value % rhs, 0); }

        // Arithmetic, Plaintext-Enc Op
        inline friend enc_uint64 operator+(uint64_t lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_uint64(lhs + rhs.value, 0); }
        inline friend enc_uint64 operator-(uint64_t lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_uint64(lhs - rhs.value, 0); }
        inline friend enc_uint64 operator*(uint64_t lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_uint64(lhs * rhs.value, 0); }
        inline friend enc_uint64 operator/(uint64_t lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_uint64(lhs / rhs.value, 0); }
        inline friend enc_uint64 operator%(uint64_t lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_uint64(lhs % rhs.value, 0); }
        // Logic, Enc-Enc Op
        inline friend enc_bool operator==(enc_uint64 lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_bool(lhs.value == rhs.value); }
        inline friend enc_bool operator!=(enc_uint64 lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_bool(lhs.value != rhs.value); }
        inline friend enc_bool operator<(enc_uint64 lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_bool(lhs.value < rhs.value); }
        inline friend enc_bool operator<=(enc_uint64 lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_bool(lhs.value <= rhs.value); }
        inline friend enc_bool operator>(enc_uint64 lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_bool(lhs.value > rhs.value); }
        inline friend enc_bool operator>=(enc_uint64 lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_bool(lhs.value >= rhs.value); }
        inline friend enc_bool operator&&(enc_uint64 lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_bool(ct_and(lhs.value, rhs.value)); }
        inline friend enc_bool operator||(enc_uint64 lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_bool(ct_or(lhs.value, rhs.value)); }
        // Logic, Enc-Plaintext Op
        inline friend enc_bool operator==(enc_uint64 lhs, uint64_t rhs) __attribute__((always_inline)) { return enc_bool(lhs.value == rhs); }
        inline friend enc_bool operator!=(enc_uint64 lhs, uint64_t rhs) __attribute__((always_inline)) { return enc_bool(lhs.value != rhs); }
        inline friend enc_bool operator<(enc_uint64 lhs, uint64_t rhs) __attribute__((always_inline)) { return enc_bool(lhs.value < rhs); }
        inline friend enc_bool operator<=(enc_uint64 lhs, uint64_t rhs) __attribute__((always_inline)) { return enc_bool(lhs.value <= rhs); }
        inline friend enc_bool operator>(enc_uint64 lhs, uint64_t rhs) __attribute__((always_inline)) { return enc_bool(lhs.value > rhs); }
        inline friend enc_bool operator>=(enc_uint64 lhs, uint64_t rhs) __attribute__((always_inline)) { return enc_bool(lhs.value >= rhs); }
        inline friend enc_bool operator&&(enc_uint64 lhs, uint64_t rhs) __attribute__((always_inline)) { return enc_bool(ct_and(lhs.value, rhs)); }
        inline friend enc_bool operator||(enc_uint64 lhs, uint64_t rhs) __attribute__((always_inline)) { return enc_bool(ct_or(lhs.value, rhs)); }
        // Logic, Plaintext-Enc Op
        inline friend enc_bool operator==(uint64_t lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_bool(lhs == rhs.value); }
        inline friend enc_bool operator!=(uint64_t lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_bool(lhs != rhs.value); }
        inline friend enc_bool operator<(uint64_t lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_bool(lhs < rhs.value); }
        inline friend enc_bool operator<=(uint64_t lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_bool(lhs <= rhs.value); }
        inline friend enc_bool operator>(uint64_t lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_bool(lhs > rhs.value); }
        inline friend enc_bool operator>=(uint64_t lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_bool(lhs >= rhs.value); }
        inline friend enc_bool operator&&(uint64_t lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_bool(ct_and(lhs, rhs.value)); }
        inline friend enc_bool operator||(uint64_t lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_bool(ct_or(lhs, rhs.value)); }
        // Bitwise, Enc-Enc Op
        inline friend enc_uint64 operator<<(enc_uint64 lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_uint64(lhs.value << rhs.value, 0); }
        inline friend enc_uint64 operator>>(enc_uint64 lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_uint64(lhs.value >> rhs.value, 0); }
        inline friend enc_uint64 operator|(enc_uint64 lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_uint64(lhs.value | rhs.value, 0); }
        inline friend enc_uint64 operator&(enc_uint64 lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_uint64(lhs.value & rhs.value, 0); }
        // Bitwise, Enc-Plaintext Op
        inline friend enc_uint64 operator<<(enc_uint64 lhs, uint64_t rhs) __attribute__((always_inline)) { return enc_uint64(lhs.value << rhs, 0); }
        inline friend enc_uint64 operator>>(enc_uint64 lhs, uint64_t rhs) __attribute__((always_inline)) { return enc_uint64(lhs.value >> rhs, 0); }
        inline friend enc_uint64 operator|(enc_uint64 lhs, uint64_t rhs) __attribute__((always_inline)) { return enc_uint64(lhs.value | rhs, 0); }
        inline friend enc_uint64 operator&(enc_uint64 lhs, uint64_t rhs) __attribute__((always_inline)) { return enc_uint64(lhs.value & rhs, 0); }
        // Bitwise, Plaintext-Enc Op
        inline friend enc_uint64 operator<<(uint64_t lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_uint64(lhs << rhs.value, 0); }
        inline friend enc_uint64 operator>>(uint64_t lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_uint64(lhs >> rhs.value, 0); }
        inline friend enc_uint64 operator|(uint64_t lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_uint64(lhs | rhs.value, 0); }
        inline friend enc_uint64 operator&(uint64_t lhs, enc_uint64 rhs) __attribute__((always_inline)) { return enc_uint64(lhs & rhs.value, 0); }
        /******************************/
        /*** Three-Input Operations ***/
        inline friend enc_uint64 CMOV(enc_bool cond, enc_uint64 v_true, enc_uint64 v_false) __attribute__((always_inline))
        {
            uint64_t result;
            __asm__ __volatile__(
                "test   %1, %1;"
                "cmovz  %3, %0;" // zero flag cleared?
                "cmovnz %2, %0;" // zero flag not cleared?
                : "=r"(result)
                : "r"(cond.getValue()), "r"(v_true.value), "r"(v_false.value)
                : "cc");
            return enc_uint64(result);
        }
        /********************/
        /*** Type Casting ***/
        operator bool() const
        {
            log("EXTERNAL CAST TO BOOL\n");
            abort();
        }
        operator char() const
        {
            log("EXTERNAL CAST TO CHAR\n");
            abort();
        }
        operator int() const
        {
            log("EXTERNAL CAST TO INT\n");
            abort();
        }
        operator unsigned int() const
        {
            log("EXTERNAL CAST TO UNSIGNED INT\n");
            abort();
        }
        operator long() const
        {
            log("EXTERNAL CAST TO LONG\n");
            abort();
        }
        operator unsigned long() const
        {
            log("EXTERNAL CAST TO UNSIGNED LONG\n");
            abort();
        }
        operator double() const
        {
            log("EXTERNAL CAST TO DOUBLE\n");
            abort();
        }
        operator float() const
        {
            log("EXTERNAL CAST TO FLOAT\n");
            abort();
        }
        operator enc_double();
        operator enc_float();
        operator enc_int();
        operator enc_uint32();
        operator enc_long();
        operator enc_ulong();
        /*************/
        /*** Math ***/
        // N/A
        /********************************/
        /*** Get/Set Helper Functions ***/
        inline uint64_t getValue() __attribute__((always_inline))
        { /*log("EXTERNAL CALL TO UNSAFE VALUE ACCESS\n");*/
            return value;
        }
        inline uint64_t decValue() __attribute__((always_inline))
        {
            return value + unsigned_global_untaint;
        }
    } enc_uint64;
    /************************************************************************************/

    /*****************************************************************************/
    /*  · Encrypted Unsigned Integer
            Keyword: enc_uint32
    */
    typedef struct enc_uint32
    {
    protected:
        unsigned int value;
        std::aligned_storage<12, 4>::type aligned_data;
        /*******************************/
        /*** Equality & Constructors ***/
    public:
        inline enc_uint32() __attribute__((always_inline)) { value = unsigned_global_zero; }
        inline enc_uint32(unsigned int v) __attribute__((always_inline)) { value = unsigned_global_zero + v; }

    protected:
        inline enc_uint32(unsigned int v, uint32_t p) __attribute__((always_inline)) { value = v; } // INTERNAL INIT ASSUMES INPUT IS TAINTED REGISTER
    public:
        // inline enc_uint32 operator=(unsigned int v) __attribute__((always_inline))
        // {
        //     value = global_zero + v;
        //     return *this;
        // }
        // inline enc_uint32 operator=(enc_ulong v) __attribute__((always_inline))
        // {
        //     enc_uint32 temp = v;
        //     value = temp.value;
        //     return *this;
        // }
        /*****************************/
        /*** Zero-Input Operations ***/
        inline enc_uint32 operator++() __attribute__((always_inline))
        {
            enc_uint32 ret = 0;
            ret.value = ++value;
            return ret;
        }
        inline enc_uint32 operator++(int) __attribute__((always_inline))
        {
            enc_uint32 ret = 0;
            ret.value = value++;
            return ret;
        }
        inline enc_uint32 operator-() __attribute__((always_inline))
        {
            enc_uint32 ret = -value;
            return ret;
        }
        /****************************/
        /*** One-Input Operations ***/
        inline enc_uint32 operator+=(const unsigned int &rhs) __attribute__((always_inline))
        {
            unsigned int ret = value + rhs;
            this->value = ret;
            return *this;
        }
        inline enc_uint32 operator-=(const unsigned int &rhs) __attribute__((always_inline))
        {
            unsigned int ret = value - rhs;
            this->value = ret;
            return *this;
        }
        inline enc_uint32 operator&=(const unsigned int &rhs) __attribute__((always_inline))
        {
            unsigned int ret = value & rhs;
            this->value = ret;
            return *this;
        }
        inline enc_uint32 operator/=(const unsigned int &rhs) __attribute__((always_inline))
        {
            unsigned int ret = value / rhs;
            this->value = ret;
            return *this;
        }
        /****************************/
        /*** Two-Input Operations ***/
        // Arithmetic, Enc-Enc Op
        inline friend enc_uint32 operator+(enc_uint32 lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value + rhs.value, 0); }
        inline friend enc_uint32 operator-(enc_uint32 lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value - rhs.value, 0); }
        inline friend enc_uint32 operator*(enc_uint32 lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value * rhs.value, 0); }
        inline friend enc_uint32 operator/(enc_uint32 lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value / rhs.value, 0); }
        inline friend enc_uint32 operator%(enc_uint32 lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value % rhs.value, 0); }
        // Arithmetic, Enc-Plaintext Op
        inline friend enc_uint32 operator+(enc_uint32 lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value + rhs, 0); }
        inline friend enc_uint32 operator-(enc_uint32 lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value - rhs, 0); }
        inline friend enc_uint32 operator*(enc_uint32 lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value * rhs, 0); }
        inline friend enc_uint32 operator/(enc_uint32 lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value / rhs, 0); }
        inline friend enc_uint32 operator%(enc_uint32 lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value % rhs, 0); }
        inline friend enc_uint32 operator+(enc_uint32 lhs, int rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value + rhs, 0); }
        inline friend enc_uint32 operator-(enc_uint32 lhs, int rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value - rhs, 0); }
        inline friend enc_uint32 operator*(enc_uint32 lhs, int rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value * rhs, 0); }
        inline friend enc_uint32 operator/(enc_uint32 lhs, int rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value / rhs, 0); }
        inline friend enc_uint32 operator%(enc_uint32 lhs, int rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value % rhs, 0); }
        // Arithmetic, Plaintext-Enc Op
        inline friend enc_uint32 operator+(unsigned int lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_uint32(lhs + rhs.value, 0); }
        inline friend enc_uint32 operator-(unsigned int lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_uint32(lhs - rhs.value, 0); }
        inline friend enc_uint32 operator*(unsigned int lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_uint32(lhs * rhs.value, 0); }
        inline friend enc_uint32 operator/(unsigned int lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_uint32(lhs / rhs.value, 0); }
        inline friend enc_uint32 operator%(unsigned int lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_uint32(lhs % rhs.value, 0); }
        // Logic, Enc-Enc Op
        inline friend enc_bool operator==(enc_uint32 lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_bool(lhs.value == rhs.value); }
        inline friend enc_bool operator!=(enc_uint32 lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_bool(lhs.value != rhs.value); }
        inline friend enc_bool operator<(enc_uint32 lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_bool(lhs.value < rhs.value); }
        inline friend enc_bool operator<=(enc_uint32 lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_bool(lhs.value <= rhs.value); }
        inline friend enc_bool operator>(enc_uint32 lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_bool(lhs.value > rhs.value); }
        inline friend enc_bool operator>=(enc_uint32 lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_bool(lhs.value >= rhs.value); }
        inline friend enc_bool operator&&(enc_uint32 lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_bool(ct_and(lhs.value, rhs.value)); }
        inline friend enc_bool operator||(enc_uint32 lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_bool(ct_or(lhs.value, rhs.value)); }
        // Logic, Enc-Plaintext Op
        inline friend enc_bool operator==(enc_uint32 lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_bool(lhs.value == rhs); }
        inline friend enc_bool operator!=(enc_uint32 lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_bool(lhs.value != rhs); }
        inline friend enc_bool operator<(enc_uint32 lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_bool(lhs.value < rhs); }
        inline friend enc_bool operator<=(enc_uint32 lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_bool(lhs.value <= rhs); }
        inline friend enc_bool operator>(enc_uint32 lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_bool(lhs.value > rhs); }
        inline friend enc_bool operator>=(enc_uint32 lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_bool(lhs.value >= rhs); }
        inline friend enc_bool operator&&(enc_uint32 lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_bool(ct_and(lhs.value, rhs)); }
        inline friend enc_bool operator||(enc_uint32 lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_bool(ct_or(lhs.value, rhs)); }
        inline friend enc_bool operator==(enc_uint32 lhs, int rhs) __attribute__((always_inline)) { return enc_bool((int)lhs.value == rhs); }
        inline friend enc_bool operator!=(enc_uint32 lhs, int rhs) __attribute__((always_inline)) { return enc_bool((int)lhs.value != rhs); }
        inline friend enc_bool operator<(enc_uint32 lhs, int rhs) __attribute__((always_inline)) { return enc_bool((int)lhs.value < rhs); }
        inline friend enc_bool operator<=(enc_uint32 lhs, int rhs) __attribute__((always_inline)) { return enc_bool((int)lhs.value <= rhs); }
        inline friend enc_bool operator>(enc_uint32 lhs, int rhs) __attribute__((always_inline)) { return enc_bool((int)lhs.value > rhs); }
        inline friend enc_bool operator>=(enc_uint32 lhs, int rhs) __attribute__((always_inline)) { return enc_bool((int)lhs.value >= rhs); }
        inline friend enc_bool operator&&(enc_uint32 lhs, int rhs) __attribute__((always_inline)) { return enc_bool(ct_and((int)lhs.value, rhs)); }
        inline friend enc_bool operator||(enc_uint32 lhs, int rhs) __attribute__((always_inline)) { return enc_bool(ct_or((int)lhs.value, rhs)); }
        // Logic, Plaintext-Enc Op
        inline friend enc_bool operator==(unsigned int lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_bool(lhs == rhs.value); }
        inline friend enc_bool operator!=(unsigned int lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_bool(lhs != rhs.value); }
        inline friend enc_bool operator<(unsigned int lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_bool(lhs < rhs.value); }
        inline friend enc_bool operator<=(unsigned int lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_bool(lhs <= rhs.value); }
        inline friend enc_bool operator>(unsigned int lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_bool(lhs > rhs.value); }
        inline friend enc_bool operator>=(unsigned int lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_bool(lhs >= rhs.value); }
        inline friend enc_bool operator&&(unsigned int lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_bool(ct_and(lhs, rhs.value)); }
        inline friend enc_bool operator||(unsigned int lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_bool(ct_or(lhs, rhs.value)); }
        // Bitwise, Enc-Enc Op
        inline friend enc_uint32 operator^(enc_uint32 lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value ^ rhs.value, 0); } // NEW!
        inline friend enc_uint32 operator<<(enc_uint32 lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value << rhs.value, 0); }
        inline friend enc_uint32 operator>>(enc_uint32 lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value >> rhs.value, 0); }
        inline friend enc_uint32 operator|(enc_uint32 lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value | rhs.value, 0); }
        inline friend enc_uint32 operator&(enc_uint32 lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value & rhs.value, 0); }
        // Bitwise, Enc-Plaintext Op
        inline friend enc_uint32 operator<<(enc_uint32 lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value << rhs, 0); }
        inline friend enc_uint32 operator>>(enc_uint32 lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value >> rhs, 0); }
        inline friend enc_uint32 operator|(enc_uint32 lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value | rhs, 0); }
        inline friend enc_uint32 operator&(enc_uint32 lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value & rhs, 0); }
        inline friend enc_uint32 operator<<(enc_uint32 lhs, int rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value << rhs, 0); }
        inline friend enc_uint32 operator>>(enc_uint32 lhs, int rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value >> rhs, 0); }
        inline friend enc_uint32 operator|(enc_uint32 lhs, int rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value | rhs, 0); }
        inline friend enc_uint32 operator&(enc_uint32 lhs, int rhs) __attribute__((always_inline)) { return enc_uint32(lhs.value & rhs, 0); }
        // Bitwise, Plaintext-Enc Op
        inline friend enc_uint32 operator<<(unsigned int lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_uint32(lhs << rhs.value, 0); }
        inline friend enc_uint32 operator>>(unsigned int lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_uint32(lhs >> rhs.value, 0); }
        inline friend enc_uint32 operator|(unsigned int lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_uint32(lhs | rhs.value, 0); }
        inline friend enc_uint32 operator&(unsigned int lhs, enc_uint32 rhs) __attribute__((always_inline)) { return enc_uint32(lhs & rhs.value, 0); }
        /******************************/
        /*** Three-Input Operations ***/
        inline friend enc_uint32 CMOV(enc_bool cond, enc_uint32 v_true, enc_uint32 v_false) __attribute__((always_inline))
        {
            unsigned int result;
            __asm__ __volatile__(
                "test   %1, %1;"
                "cmovz  %3, %0;" // zero flag cleared?
                "cmovnz %2, %0;" // zero flag not cleared?
                : "=r"(result)
                : "r"(cond.getValue()), "r"(v_true.value), "r"(v_false.value)
                : "cc");
            return enc_uint32(result);
        }
        /********************/
        /*** Type Casting ***/
        operator bool() const
        {
            log("EXTERNAL CAST TO BOOL\n");
            abort();
        }
        operator char() const
        {
            log("EXTERNAL CAST TO CHAR\n");
            abort();
        }
        operator int() const
        {
            log("EXTERNAL CAST TO INT\n");
            abort();
        }
        operator unsigned int() const
        {
            log("EXTERNAL CAST TO UNSIGNED INT\n");
            abort();
        }
        operator long() const
        {
            log("EXTERNAL CAST TO LONG\n");
            abort();
        }
        operator unsigned long() const
        {
            log("EXTERNAL CAST TO UNSIGNED LONG\n");
            abort();
        }
        operator double() const
        {
            log("EXTERNAL CAST TO DOUBLE\n");
            abort();
        }
        operator float() const
        {
            log("EXTERNAL CAST TO FLOAT\n");
            abort();
        }
        operator enc_double();
        operator enc_float();
        operator enc_int();
        operator enc_uint64();
        operator enc_long();
        operator enc_ulong();
        /*************/
        /*** Math ***/
        // N/A
        /********************************/
        /*** Get/Set Helper Functions ***/
        inline unsigned int getValue() __attribute__((always_inline))
        { /*log("EXTERNAL CALL TO UNSAFE VALUE ACCESS\n");*/
            return value;
        }
        inline unsigned int decValue() __attribute__((always_inline))
        {
            return value + unsigned_global_untaint;
        }

    } enc_uint32;
    /************************************************************************************/

    /*****************************************************************************/
    /*  · Encrypted Character
            Keyword: enc_char
  */
    typedef struct enc_char
    {
    protected:
        char value;
        std::aligned_storage<15, 1>::type aligned_data;

        /*******************************/
        /*** Equality & Constructors ***/
    public:
        inline enc_char() __attribute__((always_inline)) { value = signed_global_zero; }
        inline enc_char(char v) __attribute__((always_inline)) { value = signed_global_zero + v; }

    protected:
        inline enc_char(char v, uint64_t p) __attribute__((always_inline)) { value = v; } // INTERNAL INIT ASSUMES INPUT IS TAINTED REGISTER
    public:
        // inline enc_char operator=(char v) __attribute__((always_inline))
        // {
        //     value = global_zero + v;
        //     return *this;
        // }
        // inline enc_char operator=(int v) __attribute__((always_inline))
        // {
        //     value = global_zero + v;
        //     return *this;
        // }
        /****************************/
        /*** One-Input Operations ***/
        inline friend enc_char operator!(enc_char b1) __attribute__((always_inline)) { return enc_char(!b1.value, 0); }
        /****************************/
        /*** Two-Input Operations ***/
        // Arithmetic
        inline friend enc_int operator+(enc_char lhs, enc_char rhs) __attribute__((always_inline)) { return enc_int(lhs.value + rhs.value); }
        inline friend enc_int operator-(enc_char lhs, enc_char rhs) __attribute__((always_inline)) { return enc_int(lhs.value - rhs.value); }
        // Logic, Enc-Enc Op
        inline friend enc_bool operator==(enc_char lhs, enc_char rhs) __attribute__((always_inline)) { return enc_bool(lhs.value == rhs.value); }
        inline friend enc_bool operator!=(enc_char lhs, enc_char rhs) __attribute__((always_inline)) { return enc_bool(lhs.value != rhs.value); }
        inline friend enc_bool operator<(enc_char lhs, enc_char rhs) __attribute__((always_inline)) { return enc_bool(lhs.value < rhs.value); }
        inline friend enc_bool operator<=(enc_char lhs, enc_char rhs) __attribute__((always_inline)) { return enc_bool(lhs.value <= rhs.value); }
        inline friend enc_bool operator>(enc_char lhs, enc_char rhs) __attribute__((always_inline)) { return enc_bool(lhs.value > rhs.value); }
        inline friend enc_bool operator>=(enc_char lhs, enc_char rhs) __attribute__((always_inline)) { return enc_bool(lhs.value >= rhs.value); }
        // Logic, Enc-Plaintext Op
        inline friend enc_bool operator==(enc_char lhs, char rhs) __attribute__((always_inline)) { return enc_bool(lhs.value == rhs); }
        inline friend enc_bool operator!=(enc_char lhs, char rhs) __attribute__((always_inline)) { return enc_bool(lhs.value != rhs); }
        inline friend enc_bool operator<(enc_char lhs, char rhs) __attribute__((always_inline)) { return enc_bool(lhs.value < rhs); }
        inline friend enc_bool operator<=(enc_char lhs, char rhs) __attribute__((always_inline)) { return enc_bool(lhs.value <= rhs); }
        inline friend enc_bool operator>(enc_char lhs, char rhs) __attribute__((always_inline)) { return enc_bool(lhs.value > rhs); }
        inline friend enc_bool operator>=(enc_char lhs, char rhs) __attribute__((always_inline)) { return enc_bool(lhs.value >= rhs); }
        // Logic, Plaintext-Enc Op
        inline friend enc_bool operator==(char lhs, enc_char rhs) __attribute__((always_inline)) { return enc_bool(lhs == rhs.value); }
        inline friend enc_bool operator!=(char lhs, enc_char rhs) __attribute__((always_inline)) { return enc_bool(lhs != rhs.value); }
        inline friend enc_bool operator<(char lhs, enc_char rhs) __attribute__((always_inline)) { return enc_bool(lhs < rhs.value); }
        inline friend enc_bool operator<=(char lhs, enc_char rhs) __attribute__((always_inline)) { return enc_bool(lhs <= rhs.value); }
        inline friend enc_bool operator>(char lhs, enc_char rhs) __attribute__((always_inline)) { return enc_bool(lhs > rhs.value); }
        inline friend enc_bool operator>=(char lhs, enc_char rhs) __attribute__((always_inline)) { return enc_bool(lhs >= rhs.value); }
        /******************************/
        /*** Three-Input Operations ***/
        inline friend enc_char CMOV(enc_bool cond, enc_char v_true, enc_char v_false) __attribute__((always_inline))
        {
            uint16_t result;
            __asm__ __volatile__(
                "test   %1, %1;"
                "cmovz  %3, %0;"
                "cmovnz %2, %0;"
                : "=r"(result)
                : "r"(cond.getValue()), "r"((uint16_t)v_true.value), "r"((uint16_t)v_false.value)
                : "cc");
            return enc_char(result);
        }
        inline friend enc_char CMOV(enc_bool cond, enc_char v_true, char v_false) __attribute__((always_inline))
        {
            uint16_t result;
            __asm__ __volatile__(
                "test   %1, %1;"
                "cmovz  %3, %0;"
                "cmovnz %2, %0;"
                : "=r"(result)
                : "r"(cond.getValue()), "r"((uint16_t)v_true.value), "r"((uint16_t)v_false)
                : "cc");
            return enc_char(result);
        }
        inline friend enc_char CMOV(enc_bool cond, char v_true, enc_char v_false) __attribute__((always_inline))
        {
            uint16_t result;
            __asm__ __volatile__(
                "test   %1, %1;"
                "cmovz  %3, %0;"
                "cmovnz %2, %0;"
                : "=r"(result)
                : "r"(cond.getValue()), "r"((uint16_t)v_true), "r"((uint16_t)v_false.value)
                : "cc");
            return enc_char(result);
        }
        inline friend enc_char *CMOV(enc_bool cond, enc_char *v_true, enc_char *v_false) __attribute__((always_inline))
        {
            log("WARNING:: USE OF UNVERIFIED FUNCTION\n");
            enc_char *result;
            __asm__ __volatile__(
                "test   %1, %1;"
                "cmovz  %3, %0;"
                "cmovnz %2, %0;"
                : "=r"(result)
                : "r"(cond.getValue()), "r"(v_true), "r"(v_false)
                : "cc");
            return result;
        }
        /********************/
        /*** Type Casting ***/
        operator bool() const
        {
            log("EXTERNAL CAST TO BOOL\n");
            abort();
        }
        operator char() const
        {
            log("EXTERNAL CAST TO CHAR\n");
            abort();
        }
        operator int() const
        {
            log("EXTERNAL CAST TO INT\n");
            abort();
        }
        operator unsigned int() const
        {
            log("EXTERNAL CAST TO UNSIGNED INT\n");
            abort();
        }
        operator long() const
        {
            log("EXTERNAL CAST TO LONG\n");
            abort();
        }
        operator unsigned long() const
        {
            log("EXTERNAL CAST TO UNSIGNED LONG\n");
            abort();
        }
        operator double() const
        {
            log("EXTERNAL CAST TO DOUBLE\n");
            abort();
        }
        operator float() const
        {
            log("EXTERNAL CAST TO FLOAT\n");
            abort();
        }
        // operator enc_double     ();
        // operator enc_float      ();
        operator enc_int();
        // operator enc_uint64     ();
        // operator enc_long       ();
        // operator enc_ulong      ();
        /*************/
        /*** Math ***/
        // N/A
        /********************************/
        /*** Get/Set Helper Functions ***/
        inline char getValue() __attribute__((always_inline))
        { /*log("EXTERNAL CALL TO UNSAFE VALUE ACCESS\n");*/
            return value;
        }
        inline char decValue() __attribute__((always_inline))
        {
            return value + signed_global_untaint;
        }
    } enc_char;
    /*****************************************************************************/

    /*****************************************************************************/
    /*  · Encrypted Floating Point
            Keyword: enc_float
    */
    typedef struct enc_float
    {
    protected:
        float value;
        std::aligned_storage<12, 4>::type aligned_data;

        /*******************************/
        /*** Equality & Constructors ***/
    public:
        inline enc_float() __attribute__((always_inline)) { value = global_zero; }
        inline enc_float(float v) __attribute__((always_inline)) { value = global_zero + v; }

    protected:
        inline enc_float(float v, uint64_t p) __attribute__((always_inline)) { value = v; } // INTERNAL INIT ASSUMES INPUT IS TAINTED REGISTER
    public:
        // inline enc_float operator=(float v) __attribute__((always_inline))
        // {
        //     value = global_zero + v;
        //     return *this;
        // }
        /*****************************/
        /*** Zero-Input Operations ***/
        inline enc_float operator++() __attribute__((always_inline))
        {
            enc_float ret = 0;
            ret.value = ++value;
            return ret;
        }
        inline enc_float operator++(int) __attribute__((always_inline))
        {
            enc_float ret = 0;
            ret.value = value++;
            return ret;
        }
        inline enc_float operator-() __attribute__((always_inline))
        {
            enc_float ret = -value;
            return ret;
        }
        /****************************/
        /*** One-Input Operations ***/
        inline enc_float operator+=(const float &rhs) __attribute__((always_inline))
        {
            float ret = value + rhs;
            this->value = ret;
            return *this;
        }
        inline enc_float operator+=(const int &rhs) __attribute__((always_inline))
        {
            float ret = value + rhs;
            this->value = ret;
            return *this;
        }
        inline enc_float operator+=(enc_float rhs) __attribute__((always_inline))
        {
            float ret = value + rhs.value;
            this->value = ret;
            return *this;
        }
        inline enc_float operator-=(const float &rhs) __attribute__((always_inline))
        {
            float ret = value - rhs;
            this->value = ret;
            return *this;
        }
        // inline enc_float operator&=(const float& rhs) __attribute__((always_inline))  { float ret = value & rhs; this->value = ret; return *this; }
        inline enc_float operator/=(const float &rhs) __attribute__((always_inline))
        {
            float ret = value / rhs;
            this->value = ret;
            return *this;
        }
        inline enc_float operator/=(const int &rhs) __attribute__((always_inline))
        {
            float ret = value / rhs;
            this->value = ret;
            return *this;
        }
        /****************************/
        /*** Two-Input Operations ***/
        // Arithmetic, Enc-Enc Op
        inline friend enc_float operator+(enc_float lhs, enc_float rhs) __attribute__((always_inline)) { return enc_float(lhs.value + rhs.value, 0); }
        inline friend enc_float operator-(enc_float lhs, enc_float rhs) __attribute__((always_inline)) { return enc_float(lhs.value - rhs.value, 0); }
        inline friend enc_float operator*(enc_float lhs, enc_float rhs) __attribute__((always_inline)) { return enc_float(lhs.value * rhs.value, 0); }
        inline friend enc_float operator/(enc_float lhs, enc_float rhs) __attribute__((always_inline)) { return enc_float(lhs.value / rhs.value, 0); }
        // inline friend enc_float   operator%   (enc_float lhs, enc_float rhs)   __attribute__((always_inline))  { return enc_float(lhs.value % rhs.value, 0); }
        // Arithmetic, Enc-Plaintext Op
        inline friend enc_float operator+(enc_float lhs, float rhs) __attribute__((always_inline)) { return enc_float(lhs.value + rhs, 0); }
        inline friend enc_float operator-(enc_float lhs, float rhs) __attribute__((always_inline)) { return enc_float(lhs.value - rhs, 0); }
        inline friend enc_float operator*(enc_float lhs, float rhs) __attribute__((always_inline)) { return enc_float(lhs.value * rhs, 0); }
        inline friend enc_float operator/(enc_float lhs, float rhs) __attribute__((always_inline)) { return enc_float(lhs.value / rhs, 0); }
        inline friend enc_float operator+(enc_float lhs, int rhs) __attribute__((always_inline)) { return enc_float(lhs.value + rhs, 0); }
        inline friend enc_float operator-(enc_float lhs, int rhs) __attribute__((always_inline)) { return enc_float(lhs.value - rhs, 0); }
        inline friend enc_float operator*(enc_float lhs, int rhs) __attribute__((always_inline)) { return enc_float(lhs.value * rhs, 0); }
        inline friend enc_float operator/(enc_float lhs, int rhs) __attribute__((always_inline)) { return enc_float(lhs.value / rhs, 0); }
        // inline friend enc_float   operator%   (enc_float lhs, float rhs)       __attribute__((always_inline))  { return enc_float(lhs.value % rhs, 0); }
        // Arithmetic, Plaintext-Enc Op
        inline friend enc_float operator+(float lhs, enc_float rhs) __attribute__((always_inline)) { return enc_float(lhs + rhs.value, 0); }
        inline friend enc_float operator-(float lhs, enc_float rhs) __attribute__((always_inline)) { return enc_float(lhs - rhs.value, 0); }
        inline friend enc_float operator*(float lhs, enc_float rhs) __attribute__((always_inline)) { return enc_float(lhs * rhs.value, 0); }
        inline friend enc_float operator/(float lhs, enc_float rhs) __attribute__((always_inline)) { return enc_float(lhs / rhs.value, 0); }
        // inline friend enc_float   operator%   (float lhs, enc_float rhs)       __attribute__((always_inline))  { return enc_float(lhs % rhs.value, 0); }
        // Logic, Enc-Enc Op
        inline friend enc_bool operator==(enc_float lhs, enc_float rhs) __attribute__((always_inline)) { return enc_bool(lhs.value == rhs.value); }
        inline friend enc_bool operator!=(enc_float lhs, enc_float rhs) __attribute__((always_inline)) { return enc_bool(lhs.value != rhs.value); }
        inline friend enc_bool operator<(enc_float lhs, enc_float rhs) __attribute__((always_inline)) { return enc_bool(lhs.value < rhs.value); }
        inline friend enc_bool operator<=(enc_float lhs, enc_float rhs) __attribute__((always_inline)) { return enc_bool(lhs.value <= rhs.value); }
        inline friend enc_bool operator>(enc_float lhs, enc_float rhs) __attribute__((always_inline)) { return enc_bool(lhs.value > rhs.value); }
        inline friend enc_bool operator>=(enc_float lhs, enc_float rhs) __attribute__((always_inline)) { return enc_bool(lhs.value >= rhs.value); }
        inline friend enc_bool operator&&(enc_float lhs, enc_float rhs) __attribute__((always_inline)) { return enc_bool(ct_and(lhs.value, rhs.value)); }
        inline friend enc_bool operator||(enc_float lhs, enc_float rhs) __attribute__((always_inline)) { return enc_bool(ct_or(lhs.value, rhs.value)); }
        // Logic, Enc-Plaintext Op
        inline friend enc_bool operator==(enc_float lhs, float rhs) __attribute__((always_inline)) { return enc_bool(lhs.value == rhs); }
        inline friend enc_bool operator!=(enc_float lhs, float rhs) __attribute__((always_inline)) { return enc_bool(lhs.value != rhs); }
        inline friend enc_bool operator<(enc_float lhs, float rhs) __attribute__((always_inline)) { return enc_bool(lhs.value < rhs); }
        inline friend enc_bool operator<=(enc_float lhs, float rhs) __attribute__((always_inline)) { return enc_bool(lhs.value <= rhs); }
        inline friend enc_bool operator>(enc_float lhs, float rhs) __attribute__((always_inline)) { return enc_bool(lhs.value > rhs); }
        inline friend enc_bool operator>=(enc_float lhs, float rhs) __attribute__((always_inline)) { return enc_bool(lhs.value >= rhs); }
        inline friend enc_bool operator&&(enc_float lhs, float rhs) __attribute__((always_inline)) { return enc_bool(ct_and(lhs.value, rhs)); }
        inline friend enc_bool operator||(enc_float lhs, float rhs) __attribute__((always_inline)) { return enc_bool(ct_or(lhs.value, rhs)); }
        // Logic, Plaintext-Enc Op
        inline friend enc_bool operator==(float lhs, enc_float rhs) __attribute__((always_inline)) { return enc_bool(lhs == rhs.value); }
        inline friend enc_bool operator!=(float lhs, enc_float rhs) __attribute__((always_inline)) { return enc_bool(lhs != rhs.value); }
        inline friend enc_bool operator<(float lhs, enc_float rhs) __attribute__((always_inline)) { return enc_bool(lhs < rhs.value); }
        inline friend enc_bool operator<=(float lhs, enc_float rhs) __attribute__((always_inline)) { return enc_bool(lhs <= rhs.value); }
        inline friend enc_bool operator>(float lhs, enc_float rhs) __attribute__((always_inline)) { return enc_bool(lhs > rhs.value); }
        inline friend enc_bool operator>=(float lhs, enc_float rhs) __attribute__((always_inline)) { return enc_bool(lhs >= rhs.value); }
        inline friend enc_bool operator&&(float lhs, enc_float rhs) __attribute__((always_inline)) { return enc_bool(ct_and(lhs, rhs.value)); }
        inline friend enc_bool operator||(float lhs, enc_float rhs) __attribute__((always_inline)) { return enc_bool(ct_or(lhs, rhs.value)); }
        // Bitwise, Enc-Enc Op
        // inline friend enc_float     operator<<  (enc_float lhs, enc_float rhs)   __attribute__((always_inline))  { return enc_float(lhs.value << rhs.value, 0); }
        // inline friend enc_float     operator>>  (enc_float lhs, enc_float rhs)   __attribute__((always_inline))  { return enc_float(lhs.value >> rhs.value, 0); }
        // inline friend enc_float     operator|   (enc_float lhs, enc_float rhs)   __attribute__((always_inline))  { return enc_float(lhs.value | rhs.value, 0);  }
        // inline friend enc_float     operator&   (enc_float lhs, enc_float rhs)   __attribute__((always_inline))  { return enc_float(lhs.value & rhs.value, 0);  }
        // Bitwise, Enc-Plaintext Op
        // inline friend enc_float     operator<<  (enc_float lhs, float rhs)       __attribute__((always_inline))  { return enc_float(lhs.value << rhs, 0); }
        // inline friend enc_float     operator>>  (enc_float lhs, float rhs)       __attribute__((always_inline))  { return enc_float(lhs.value >> rhs, 0); }
        // inline friend enc_float     operator|   (enc_float lhs, float rhs)       __attribute__((always_inline))  { return enc_float(lhs.value | rhs, 0);  }
        // inline friend enc_float     operator&   (enc_float lhs, float rhs)       __attribute__((always_inline))  { return enc_float(lhs.value & rhs, 0);  }
        // Bitwise, Plaintext-Enc Op
        // inline friend enc_float     operator<<  (float lhs, enc_float rhs)       __attribute__((always_inline))  { return enc_float(lhs << rhs.value, 0); }
        // inline friend enc_float     operator>>  (float lhs, enc_float rhs)       __attribute__((always_inline))  { return enc_float(lhs >> rhs.value, 0); }
        // inline friend enc_float     operator|   (float lhs, enc_float rhs)       __attribute__((always_inline))  { return enc_float(lhs | rhs.value, 0);  }
        // inline friend enc_float     operator&   (float lhs, enc_float rhs)       __attribute__((always_inline))  { return enc_float(lhs & rhs.value, 0);  }
        /******************************/
        /*** Three-Input Operations ***/
        inline friend enc_float CMOV(enc_bool cond, enc_float v_true, enc_float v_false) __attribute__((always_inline))
        {
            float result;
            __asm__ __volatile__(
                "test   %1, %1;"
                "cmovz  %3, %0;" // zero flag cleared?
                "cmovnz %2, %0;" // zero flag not cleared?
                : "=r"(result)
                : "r"(cond.getValue()), "r"(v_true.value), "r"(v_false.value)
                : "cc");
            return enc_float(result);
        }
        /********************/
        /*** Type Casting ***/
        operator bool() const
        {
            log("EXTERNAL CAST TO BOOL\n");
            abort();
        }
        operator char() const
        {
            log("EXTERNAL CAST TO CHAR\n");
            abort();
        }
        operator int() const
        {
            log("EXTERNAL CAST TO INT\n");
            abort();
        }
        operator unsigned int() const
        {
            log("EXTERNAL CAST TO UNSIGNED INT\n");
            abort();
        }
        operator long() const
        {
            log("EXTERNAL CAST TO LONG\n");
            abort();
        }
        operator unsigned long() const
        {
            log("EXTERNAL CAST TO UNSIGNED LONG\n");
            abort();
        }
        operator double() const
        {
            log("EXTERNAL CAST TO DOUBLE\n");
            abort();
        }
        operator float() const
        {
            log("EXTERNAL CAST TO FLOAT\n");
            abort();
        }
        operator enc_double();
        operator enc_int();
        operator enc_uint32();
        operator enc_uint64();
        operator enc_long();
        operator enc_ulong();
        /*************/
        /*** Math ***/
        // N/A
        /********************************/
        /*** Get/Set Helper Functions ***/
        inline float getValue() __attribute__((always_inline))
        { /*log("EXTERNAL CALL TO UNSAFE VALUE ACCESS\n");*/
            return value;
        }
        inline float decValue() __attribute__((always_inline))
        {
            return value + global_untaint;
        }
    } enc_float;
    /************************************************************************************/

    /*****************************************************************************/
    /*  · Encrypted Double
            Keyword: enc_double
    */
    typedef struct enc_double
    {
    protected:
        double value;
        std::aligned_storage<8, 8>::type aligned_data;

        /*******************************/
        /*** Equality & Constructors ***/
    public:
        inline enc_double() __attribute__((always_inline)) { value = global_zero; }
        inline enc_double(double v) __attribute__((always_inline)) { value = global_zero + v; }

    protected:
        inline enc_double(double v, uint64_t p) __attribute__((always_inline)) { value = v; } // INTERNAL INIT ASSUMES INPUT IS TAINTED REGISTER
    public:
        // inline enc_double operator=(double v) __attribute__((always_inline))
        // {
        //     value = global_zero + v;
        //     return *this;
        // }
        /*****************************/
        /*** Zero-Input Operations ***/
        inline enc_double operator++() __attribute__((always_inline))
        {
            enc_double ret = 0;
            ret.value = ++value;
            return ret;
        }
        inline enc_double operator++(int) __attribute__((always_inline))
        {
            enc_double ret = 0;
            ret.value = value++;
            return ret;
        }
        inline enc_double operator-() __attribute__((always_inline))
        {
            enc_double ret = -value;
            return ret;
        }
        /****************************/
        /*** One-Input Operations ***/
        inline enc_double operator+=(const double &rhs) __attribute__((always_inline))
        {
            double ret = value + rhs;
            this->value = ret;
            return *this;
        }
        inline enc_double operator+=(enc_double rhs) __attribute__((always_inline))
        {
            double ret = value + rhs.value;
            this->value = ret;
            return *this;
        }
        // inline enc_double operator+=(enc_float     rhs) __attribute__((always_inline))  { log("Call to unverifed function: encdouble += enc_float\n", 0); enc_double ret = ((enc_double)rhs) + this->value; this->value = ret.value; return *this; }
        inline enc_double operator-=(const double &rhs) __attribute__((always_inline))
        {
            double ret = value - rhs;
            this->value = ret;
            return *this;
        }
        // inline enc_double operator&=(const double& rhs) __attribute__((always_inline))  { double ret = value & rhs; this->value = ret; return *this; }
        inline enc_double operator/=(const double &rhs) __attribute__((always_inline))
        {
            double ret = value / rhs;
            this->value = ret;
            return *this;
        }
        /****************************/
        /*** Two-Input Operations ***/
        // Arithmetic, Enc-Enc Op
        inline friend enc_double operator+(enc_double lhs, enc_double rhs) __attribute__((always_inline)) { return enc_double(lhs.value + rhs.value, 0); }
        inline friend enc_double operator-(enc_double lhs, enc_double rhs) __attribute__((always_inline)) { return enc_double(lhs.value - rhs.value, 0); }
        inline friend enc_double operator*(enc_double lhs, enc_double rhs) __attribute__((always_inline)) { return enc_double(lhs.value * rhs.value, 0); }
        inline friend enc_double operator/(enc_double lhs, enc_double rhs) __attribute__((always_inline)) { return enc_double(lhs.value / rhs.value, 0); }
        // inline friend enc_double   operator%   (enc_double lhs, enc_double rhs)   __attribute__((always_inline))  { return enc_double(lhs.value % rhs.value); }
        // Arithmetic, Enc-Enc Op
        inline friend enc_double operator+(enc_double lhs, enc_int rhs) __attribute__((always_inline))
        {
            enc_double temp = rhs;
            return lhs + temp;
        } // NEW
        inline friend enc_double operator+(enc_double lhs, enc_float rhs) __attribute__((always_inline))
        {
            enc_double temp = rhs;
            return lhs + temp;
        } // NEW
        inline friend enc_double operator+(enc_float lhs, enc_double rhs) __attribute__((always_inline))
        {
            enc_double temp = lhs;
            return rhs + temp;
        } // NEW
        // inline friend enc_double   operator+   (enc_double lhs, enc_float rhs) __attribute__((always_inline))  { log("Call to unverifed function: encdouble op enc_float\n"); return lhs + ((enc_double) rhs); }
        // inline friend enc_double   operator-   (enc_double lhs, enc_int rhs)   __attribute__((always_inline))  { log("Call to unverifed function: encdouble op enc_int\n"); return lhs - ((enc_double) rhs); }
        // inline friend enc_double   operator*   (enc_double lhs, enc_int rhs)   __attribute__((always_inline))  { log("Call to unverifed function: encdouble op enc_int\n"); return lhs * ((enc_double) rhs); }
        // inline friend enc_double   operator/   (enc_double lhs, enc_int rhs)   __attribute__((always_inline))  { log("Call to unverifed function: encdouble op enc_int\n"); return lhs / ((enc_double) rhs); }
        // inline friend enc_double   operator%   (enc_double lhs, enc_int rhs)   __attribute__((always_inline))  { log("Call to unverifed function: encdouble op enc_int\n"); return lhs % ((enc_double) rhs); }
        // Arithmetic, Enc-Plaintext Op
        inline friend enc_double operator+(enc_double lhs, double rhs) __attribute__((always_inline)) { return enc_double(lhs.value + rhs, 0); }
        inline friend enc_double operator-(enc_double lhs, double rhs) __attribute__((always_inline)) { return enc_double(lhs.value - rhs, 0); }
        inline friend enc_double operator*(enc_double lhs, double rhs) __attribute__((always_inline)) { return enc_double(lhs.value * rhs, 0); }
        inline friend enc_double operator/(enc_double lhs, double rhs) __attribute__((always_inline)) { return enc_double(lhs.value / rhs, 0); }
        inline friend enc_double operator+(enc_double lhs, int rhs) __attribute__((always_inline)) { return enc_double(lhs.value + rhs, 0); }
        inline friend enc_double operator-(enc_double lhs, int rhs) __attribute__((always_inline)) { return enc_double(lhs.value - rhs, 0); }
        inline friend enc_double operator*(enc_double lhs, int rhs) __attribute__((always_inline)) { return enc_double(lhs.value * rhs, 0); }
        inline friend enc_double operator/(enc_double lhs, int rhs) __attribute__((always_inline)) { return enc_double(lhs.value / rhs, 0); }
        inline friend enc_double operator+(enc_double lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_double(lhs.value + rhs, 0); }
        inline friend enc_double operator-(enc_double lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_double(lhs.value - rhs, 0); }
        inline friend enc_double operator*(enc_double lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_double(lhs.value * rhs, 0); }
        inline friend enc_double operator/(enc_double lhs, unsigned int rhs) __attribute__((always_inline)) { return enc_double(lhs.value / rhs, 0); }
        // inline friend enc_double   operator%   (enc_double lhs, double rhs)       __attribute__((always_inline))  { return enc_double(lhs.value % rhs, 0); }
        // Arithmetic, Plaintext-Enc Op
        inline friend enc_double operator+(double lhs, enc_double rhs) __attribute__((always_inline)) { return enc_double(lhs + rhs.value, 0); }
        inline friend enc_double operator-(double lhs, enc_double rhs) __attribute__((always_inline)) { return enc_double(lhs - rhs.value, 0); }
        inline friend enc_double operator*(double lhs, enc_double rhs) __attribute__((always_inline)) { return enc_double(lhs * rhs.value, 0); }
        inline friend enc_double operator/(double lhs, enc_double rhs) __attribute__((always_inline)) { return enc_double(lhs / rhs.value, 0); }
        // inline friend enc_double   operator%   (double lhs, enc_double rhs)       __attribute__((always_inline))  { return enc_double(lhs % rhs.value, 0); }
        // Logic, Enc-Enc Op
        inline friend enc_bool operator==(enc_double lhs, enc_double rhs) __attribute__((always_inline)) { return enc_bool(lhs.value == rhs.value); }
        inline friend enc_bool operator!=(enc_double lhs, enc_double rhs) __attribute__((always_inline)) { return enc_bool(lhs.value != rhs.value); }
        inline friend enc_bool operator<(enc_double lhs, enc_double rhs) __attribute__((always_inline)) { return enc_bool(lhs.value < rhs.value); }
        inline friend enc_bool operator<=(enc_double lhs, enc_double rhs) __attribute__((always_inline)) { return enc_bool(lhs.value <= rhs.value); }
        inline friend enc_bool operator>(enc_double lhs, enc_double rhs) __attribute__((always_inline)) { return enc_bool(lhs.value > rhs.value); }
        inline friend enc_bool operator>=(enc_double lhs, enc_double rhs) __attribute__((always_inline)) { return enc_bool(lhs.value >= rhs.value); }
        inline friend enc_bool operator&&(enc_double lhs, enc_double rhs) __attribute__((always_inline)) { return enc_bool(ct_and(lhs.value, rhs.value)); }
        inline friend enc_bool operator||(enc_double lhs, enc_double rhs) __attribute__((always_inline)) { return enc_bool(ct_or(lhs.value, rhs.value)); }
        // Logic, Enc-Enc Op
        inline friend enc_bool operator==(enc_long lhs, enc_double rhs) __attribute__((always_inline))
        {
            enc_double temp = lhs;
            return (temp == rhs);
        }
        inline friend enc_bool operator!=(enc_long lhs, enc_double rhs) __attribute__((always_inline))
        {
            enc_double temp = lhs;
            return (temp != rhs);
        }
        inline friend enc_bool operator<(enc_long lhs, enc_double rhs) __attribute__((always_inline))
        {
            enc_double temp = lhs;
            return (temp < rhs);
        }
        inline friend enc_bool operator<=(enc_long lhs, enc_double rhs) __attribute__((always_inline))
        {
            enc_double temp = lhs;
            return (temp <= rhs);
        }
        inline friend enc_bool operator>(enc_long lhs, enc_double rhs) __attribute__((always_inline))
        {
            enc_double temp = lhs;
            return (temp > rhs);
        }
        inline friend enc_bool operator>=(enc_long lhs, enc_double rhs) __attribute__((always_inline))
        {
            enc_double temp = lhs;
            return (temp >= rhs);
        }
        inline friend enc_bool operator&&(enc_long lhs, enc_double rhs) __attribute__((always_inline))
        {
            enc_double temp = lhs;
            return (temp && rhs);
        }
        inline friend enc_bool operator||(enc_long lhs, enc_double rhs) __attribute__((always_inline))
        {
            enc_double temp = lhs;
            return (temp || rhs);
        }
        // Logic, Enc-Plaintext Op
        inline friend enc_bool operator==(enc_double lhs, double rhs) __attribute__((always_inline)) { return enc_bool(lhs.value == rhs); }
        inline friend enc_bool operator!=(enc_double lhs, double rhs) __attribute__((always_inline)) { return enc_bool(lhs.value != rhs); }
        inline friend enc_bool operator<(enc_double lhs, double rhs) __attribute__((always_inline)) { return enc_bool(lhs.value < rhs); }
        inline friend enc_bool operator<=(enc_double lhs, double rhs) __attribute__((always_inline)) { return enc_bool(lhs.value <= rhs); }
        inline friend enc_bool operator>(enc_double lhs, double rhs) __attribute__((always_inline)) { return enc_bool(lhs.value > rhs); }
        inline friend enc_bool operator>=(enc_double lhs, double rhs) __attribute__((always_inline)) { return enc_bool(lhs.value >= rhs); }
        inline friend enc_bool operator&&(enc_double lhs, double rhs) __attribute__((always_inline)) { return enc_bool(ct_and(lhs.value, rhs)); }
        inline friend enc_bool operator||(enc_double lhs, double rhs) __attribute__((always_inline)) { return enc_bool(ct_or(lhs.value, rhs)); }
        inline friend enc_bool operator==(enc_double lhs, int rhs) __attribute__((always_inline)) { return enc_bool(lhs.value == rhs); }
        inline friend enc_bool operator!=(enc_double lhs, int rhs) __attribute__((always_inline)) { return enc_bool(lhs.value != rhs); }
        inline friend enc_bool operator<(enc_double lhs, int rhs) __attribute__((always_inline)) { return enc_bool(lhs.value < rhs); }
        inline friend enc_bool operator<=(enc_double lhs, int rhs) __attribute__((always_inline)) { return enc_bool(lhs.value <= rhs); }
        inline friend enc_bool operator>(enc_double lhs, int rhs) __attribute__((always_inline)) { return enc_bool(lhs.value > rhs); }
        inline friend enc_bool operator>=(enc_double lhs, int rhs) __attribute__((always_inline)) { return enc_bool(lhs.value >= rhs); }
        inline friend enc_bool operator&&(enc_double lhs, int rhs) __attribute__((always_inline)) { return enc_bool(ct_and(lhs.value, rhs)); }
        inline friend enc_bool operator||(enc_double lhs, int rhs) __attribute__((always_inline)) { return enc_bool(ct_or(lhs.value, rhs)); }
        // Logic, Plaintext-Enc Op
        inline friend enc_bool operator==(double lhs, enc_double rhs) __attribute__((always_inline)) { return enc_bool(lhs == rhs.value); }
        inline friend enc_bool operator!=(double lhs, enc_double rhs) __attribute__((always_inline)) { return enc_bool(lhs != rhs.value); }
        inline friend enc_bool operator<(double lhs, enc_double rhs) __attribute__((always_inline)) { return enc_bool(lhs < rhs.value); }
        inline friend enc_bool operator<=(double lhs, enc_double rhs) __attribute__((always_inline)) { return enc_bool(lhs <= rhs.value); }
        inline friend enc_bool operator>(double lhs, enc_double rhs) __attribute__((always_inline)) { return enc_bool(lhs > rhs.value); }
        inline friend enc_bool operator>=(double lhs, enc_double rhs) __attribute__((always_inline)) { return enc_bool(lhs >= rhs.value); }
        inline friend enc_bool operator&&(double lhs, enc_double rhs) __attribute__((always_inline)) { return enc_bool(ct_and(lhs, rhs.value)); }
        inline friend enc_bool operator||(double lhs, enc_double rhs) __attribute__((always_inline)) { return enc_bool(ct_or(lhs, rhs.value)); }
        // // Bitwise, Enc-Enc Op
        //     inline friend enc_double     operator<<  (enc_double lhs, enc_double rhs)   __attribute__((always_inline))  { return enc_double(lhs.value << rhs.value, 0); }
        //     inline friend enc_double     operator>>  (enc_double lhs, enc_double rhs)   __attribute__((always_inline))  { return enc_double(lhs.value >> rhs.value, 0); }
        //     inline friend enc_double     operator|   (enc_double lhs, enc_double rhs)   __attribute__((always_inline))  { return enc_double(lhs.value | rhs.value, 0);  }
        //     inline friend enc_double     operator&   (enc_double lhs, enc_double rhs)   __attribute__((always_inline))  { return enc_double(lhs.value & rhs.value, 0);  }
        // Bitwise, Enc-Plaintext Op
        // inline friend enc_double     operator<<  (enc_double lhs, double rhs)       __attribute__((always_inline))  { return enc_double(lhs.value << rhs, 0); }
        // inline friend enc_double     operator>>  (enc_double lhs, double rhs)       __attribute__((always_inline))  { return enc_double(lhs.value >> rhs, 0); }
        // inline friend enc_double     operator|   (enc_double lhs, double rhs)       __attribute__((always_inline))  { return enc_double(lhs.value | rhs, 0);  }
        // inline friend enc_double     operator&   (enc_double lhs, double rhs)       __attribute__((always_inline))  { return enc_double(lhs.value & rhs, 0);  }
        // Bitwise, Plaintext-Enc Op
        // inline friend enc_double     operator<<  (double lhs, enc_double rhs)       __attribute__((always_inline))  { return enc_double(lhs << rhs.value, 0); }
        // inline friend enc_double     operator>>  (double lhs, enc_double rhs)       __attribute__((always_inline))  { return enc_double(lhs >> rhs.value, 0); }
        // inline friend enc_double     operator|   (double lhs, enc_double rhs)       __attribute__((always_inline))  { return enc_double(lhs | rhs.value, 0);  }
        // inline friend enc_double     operator&   (double lhs, enc_double rhs)       __attribute__((always_inline))  { return enc_double(lhs & rhs.value, 0);  }
        /******************************/
        /*** Three-Input Operations ***/
        inline friend enc_double CMOV(enc_bool cond, enc_double v_true, enc_double v_false) __attribute__((always_inline))
        {
            double result;
            __asm__ __volatile__(
                "test   %1, %1;"
                "cmovz  %3, %0;" // zero flag cleared?
                "cmovnz %2, %0;" // zero flag not cleared?
                : "=r"(result)
                : "r"(cond.getValue()), "r"(v_true.value), "r"(v_false.value)
                : "cc");
            return enc_double(result);
        }
        inline friend enc_double CMOV(enc_bool cond, enc_double v_true, enc_int v_false) __attribute__((always_inline))
        {
            double result;
            enc_double v_false_cast = v_false;
            __asm__ __volatile__(
                "test   %1, %1;"
                "cmovz  %3, %0;" // zero flag cleared?
                "cmovnz %2, %0;" // zero flag not cleared?
                : "=r"(result)
                : "r"(cond.getValue()), "r"(v_true.value), "r"(v_false_cast.value)
                : "cc");
            return enc_double(result);
        }
        inline friend enc_double CMOV(enc_bool cond, enc_int v_true, enc_double v_false) __attribute__((always_inline))
        {
            double result;
            enc_double v_true_cast = v_true;
            __asm__ __volatile__(
                "test   %1, %1;"
                "cmovz  %3, %0;" // zero flag cleared?
                "cmovnz %2, %0;" // zero flag not cleared?
                : "=r"(result)
                : "r"(cond.getValue()), "r"(v_true_cast.value), "r"(v_false.value)
                : "cc");
            return enc_double(result);
        }
        /********************/
        /*** Type Casting ***/
        operator bool() const
        {
            log("EXTERNAL CAST TO BOOL\n");
            abort();
        }
        operator char() const
        {
            log("EXTERNAL CAST TO CHAR\n");
            abort();
        }
        operator int() const
        {
            log("EXTERNAL CAST TO INT\n");
            abort();
        }
        operator unsigned int() const
        {
            log("EXTERNAL CAST TO UNSIGNED INT\n");
            abort();
        }
        operator long() const
        {
            log("EXTERNAL CAST TO LONG\n");
            abort();
        }
        operator unsigned long() const
        {
            log("EXTERNAL CAST TO UNSIGNED LONG\n");
            abort();
        }
        operator double() const
        {
            log("EXTERNAL CAST TO DOUBLE\n");
            abort();
        }
        operator float() const
        {
            log("EXTERNAL CAST TO FLOAT\n");
            abort();
        }
        operator enc_double();
        operator enc_float();
        operator enc_int();
        operator enc_uint32();
        operator enc_uint64();
        operator enc_long();
        operator enc_ulong();
        /*************/
        /*** Math ***/
        // N/A
        /********************************/
        /*** Get/Set Helper Functions ***/
        inline double getValue() __attribute__((always_inline))
        { /*log("EXTERNAL CALL TO UNSAFE VALUE ACCESS\n");*/
            return value;
        }
        inline double decValue() __attribute__((always_inline))
        {
            return value + global_untaint;
        }
    } enc_double;
    /************************************************************************************/

    // Derived C++ Data Types
    /************************************************************************************/
    /*  · Array
            An ordered collection of items stored at adjacent memory locations.
            All array elements have the same data type. Array elements are accessed
            by their index, however C/C++ does not support out of bounds checking.
    */
    /*  + String: NEW!
     */
    /*  - Function: NOT SUPPORTED
            A block of code that performs some specific task.
    */
    /*  - Pointer: NOT SUPPORTED
            A symbolic representation of memory addresses that enables programs to
            simulate call-by-reference and manipulate dynamic data structures.
    */
    /*  - Reference: NOT SUPPORTED
            An alternative name for an existing variable. A variable is is declared
            as a reference by putting '&' in the declaration.
    */
    /************************************************************************************/

    // User-Defined C++ Data Types
    /************************************************************************************/
    /*  - Class: NOT SUPPORTED
            A user-defined data type that holds its own data members and member functions,
            which are accessed and used via creating an instance of the class.
            (Note: You could make a class with encrypted data members)
    */
    /*  - Structure: NOT SUPPORTED
            A structure is used to group items of possibly different types into a single type.
            (Note: You could make a struct with encrypted items)
    */
    /*  - Union: NOT SUPPORTED
            A structure where all members share the same memory location.
    */
    /*  · Enumeration:
            A user-defined data type in C that assigns names to integral constants, making
            program easier to read and maintain.
    */
    /************************************************************************************/
}
#endif