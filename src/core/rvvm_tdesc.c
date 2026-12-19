/*
rvvm_tdesc.c - GDB target description for RVVM.
Copyright (C) 2026  Alice Ziuziakowska <a@saccharin.moe>

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.
*/

#include "vector.h"
#include <core/rvvm.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <util/utils.h>

#include "rvvm_tdesc.h"

typedef vector_t(char) buffer_t;

static void buffer_print(buffer_t* buffer, const char* restrict format, ...)
{
    size_t  len;
    va_list ap;
    va_start(ap, format);
    len = vsnprintf(NULL, 0, format, ap);
    va_end(ap);

    size_t pos = vector_size(*buffer);
    vector_resize(*buffer, pos + len + 1);
    va_start(ap, format);
    vsnprintf(vector_buffer(*buffer) + pos, len + 1, format, ap);
    va_end(ap);
    vector_resize(*buffer, pos + len);
}

static forceinline void tdesc_target_begin(buffer_t* tdesc, const char* arch)
{
    buffer_print(tdesc,
                 "<?xml version=\"1.0\"?>\n"
                 "<target version=\"1.0\">\n"
                 "<architecture>%s</architecture>\n",
                 arch);
}

static forceinline void tdesc_target_end(buffer_t* tdesc)
{
    buffer_print(tdesc, "</target>\n");
}

static void tdesc_reg(buffer_t* tdesc, const char* name, uint32_t num, uint32_t bits, const char* type)
{
    buffer_print(tdesc,
                 "    "
                 "<reg name=\"%s\" regnum=\"%u\" bitsize=\"%u\""
                 " type=\"%s\"/>\n",
                 name, num, bits, type);
}

static forceinline void tdesc_feature_begin(buffer_t* tdesc, const char* name)
{
    buffer_print(tdesc, "<feature name=\"%s\">\n", name);
}

static forceinline void tdesc_feature_end(buffer_t* tdesc)
{
    buffer_print(tdesc, "</feature>\n");
}

PUBLIC char* rvvm_tdesc_create(rvvm_machine_t* machine, size_t* len)
{
    const unsigned int xlen  = machine->rv64 ? 64 : 32;
    buffer_t           tdesc = {0};

    tdesc_target_begin(&tdesc, machine->rv64 ? "riscv:rv64" : "riscv:rv32");

    tdesc_feature_begin(&tdesc, "org.gnu.gdb.riscv.cpu");
    for (unsigned x = TDESC_REGNUM_GPR_FIRST; x <= TDESC_REGNUM_GPR_LAST; x++) {
        char buf[4] = {0};
        snprintf(buf, sizeof(buf), "x%u", x - TDESC_REGNUM_GPR_FIRST);
        tdesc_reg(&tdesc, buf, x, xlen, "int");
    }
    tdesc_reg(&tdesc, "pc", TDESC_REGNUM_PC, xlen, "code_ptr");
    tdesc_feature_end(&tdesc);

#ifdef USE_FPU
    tdesc_feature_begin(&tdesc, "org.gnu.gdb.riscv.fpu");
    for (unsigned f = TDESC_REGNUM_FPR_FIRST; f <= TDESC_REGNUM_FPR_LAST; f++) {
        char buf[4] = {0};
        snprintf(buf, sizeof(buf), "f%u", f - TDESC_REGNUM_FPR_FIRST);
        tdesc_reg(&tdesc, buf, f, 64, "ieee_double");
    }
    tdesc_feature_end(&tdesc);
#endif

    tdesc_feature_begin(&tdesc, "org.gnu.gdb.riscv.csr");
#ifdef USE_FPU
    tdesc_reg(&tdesc, "fflags", TDESC_REGNUM_CSR_FFLAGS, 32, "int");
    tdesc_reg(&tdesc, "frm", TDESC_REGNUM_CSR_FRM, 32, "int");
    tdesc_reg(&tdesc, "fcsr", TDESC_REGNUM_CSR_FCSR, 32, "int");
#endif

    tdesc_reg(&tdesc, "sscratch", TDESC_REGNUM_CSR_SSCRATCH, xlen, "int");
    tdesc_reg(&tdesc, "sepc", TDESC_REGNUM_CSR_SEPC, xlen, "code_ptr");
    tdesc_reg(&tdesc, "scause", TDESC_REGNUM_CSR_SCAUSE, xlen, "int");
    tdesc_reg(&tdesc, "stval", TDESC_REGNUM_CSR_STVAL, xlen, "int");
    tdesc_reg(&tdesc, "sstatus", TDESC_REGNUM_CSR_SSTATUS, xlen, "int");
    tdesc_reg(&tdesc, "stvec", TDESC_REGNUM_CSR_STVEC, xlen, "int");
    tdesc_reg(&tdesc, "scounteren", TDESC_REGNUM_CSR_SCOUNTEREN, 32, "int");

    tdesc_reg(&tdesc, "satp", TDESC_REGNUM_CSR_SATP, xlen, "int");
    tdesc_reg(&tdesc, "mhartid", TDESC_REGNUM_CSR_MHARTID, xlen, "int");

    tdesc_reg(&tdesc, "mstatus", TDESC_REGNUM_CSR_MSTATUS, xlen, "int");
    if (!machine->rv64) {
        tdesc_reg(&tdesc, "mstatush", TDESC_REGNUM_CSR_MSTATUSH, 32, "int");
    }
    tdesc_reg(&tdesc, "medeleg", TDESC_REGNUM_CSR_MEDELEG, xlen, "int");
    tdesc_reg(&tdesc, "mideleg", TDESC_REGNUM_CSR_MIDELEG, xlen, "int");
    tdesc_reg(&tdesc, "mtvec", TDESC_REGNUM_CSR_MTVEC, xlen, "int");
    tdesc_reg(&tdesc, "mcounteren", TDESC_REGNUM_CSR_MCOUNTEREN, 32, "int");

    tdesc_reg(&tdesc, "mscratch", TDESC_REGNUM_CSR_MSCRATCH, xlen, "int");
    tdesc_reg(&tdesc, "mepc", TDESC_REGNUM_CSR_MEPC, xlen, "code_ptr");
    tdesc_reg(&tdesc, "mcause", TDESC_REGNUM_CSR_MCAUSE, xlen, "int");
    tdesc_reg(&tdesc, "mtval", TDESC_REGNUM_CSR_MTVAL, xlen, "int");
    tdesc_reg(&tdesc, "menvcfg", TDESC_REGNUM_CSR_MENVCFG, xlen, "int");
    if (!machine->rv64) {
        tdesc_reg(&tdesc, "menvcfgh", TDESC_REGNUM_CSR_MENVCFGH, 32, "int");
    }
    tdesc_reg(&tdesc, "mseccfg", TDESC_REGNUM_CSR_MSECCFG, xlen, "int");
    if (!machine->rv64) {
        tdesc_reg(&tdesc, "mseccfgh", TDESC_REGNUM_CSR_MSECCFGH, xlen, "int");
    }
    tdesc_reg(&tdesc, "mcountinhibit", TDESC_REGNUM_CSR_MCOUNTINHIBIT, 32, "int");

    tdesc_feature_end(&tdesc);

    tdesc_target_end(&tdesc);

    *len = vector_size(tdesc);
    vector_push_back(tdesc, 0);
    return vector_buffer(tdesc);
}
