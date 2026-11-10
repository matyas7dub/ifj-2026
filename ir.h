
#ifndef IR_H
#define IR_H

#include <stdbool.h>
#include <stdint.h>

/* Druhy instrukcí IR */
typedef enum {
    IR_NOP,

    /* Assign */
    IR_MOVE,

    /* Aritmetic operations */
    IR_ADD,
    IR_SUB,
    IR_MUL,
    IR_DIV,

    /* Compare operations */
    IR_LT,
    IR_LTE,
    IR_GT,
    IR_GTE,
    IR_EQ,
    IR_NEQ,

    /* Logic operations */
    IR_AND,
    IR_OR,
    IR_NOT,
    IR_NEG,

    /* Jump instructions */
    IR_LABEL,
    IR_JUMP,
    IR_JUMP_IF,

    /* Variables */
    IR_DECLARE,

    /* Functions */
    IR_FUNCTION,
    IR_FUNCTION_END,
    IR_PARAM,
    IR_ARG,       // nový opcode
    IR_CALL,
    IR_RETURN,
} IROpcode;

/* Operand types */
typedef enum {
    IR_OPERAND_NONE,
    IR_OPERAND_TEMP,
    IR_OPERAND_VARIABLE,

    IR_OPERAND_INT,
    IR_OPERAND_FLOAT,
    IR_OPERAND_STRING,
    IR_OPERAND_BOOL,
    IR_OPERAND_NIL,

    IR_OPERAND_UNIT,
    IR_OPERAND_FUNCTION,

    IR_OPERAND_LABEL
} IROperandKind;


typedef struct {
    IROperandKind kind;

    union {
        uint32_t temp_id;
        char *name;
        int64_t int_value;
        double float_value;
        char *string_value;
        bool bool_value;
        uint32_t label_id;
        char *function_name;
    } value;
} IROperand;

/* IR Instruction */
typedef struct {
    IROpcode opcode;

    IROperand result;
    IROperand arg1;
    IROperand arg2;
} IRInstruction;

/* IR Program -> instruction array */
typedef struct {
    IRInstruction *instructions;

    uint32_t count;
    uint32_t capacity;

    uint32_t next_temp;
    uint32_t next_label;
} IRProgram;

/* Create and free */
IRProgram *ir_create(void);
void ir_free(IRProgram *program);

/* ID generation */
uint32_t ir_new_temp(IRProgram *program);
uint32_t ir_new_label(IRProgram *program);

/* Operand constructors */
IROperand ir_operand_none(void);
IROperand ir_operand_temp(uint32_t id);
IROperand ir_operand_variable(const char *name);
IROperand ir_operand_int(int64_t value);
IROperand ir_operand_float(double value);
IROperand ir_operand_string(const char *value);
IROperand ir_operand_bool(bool value);
IROperand ir_operand_nil(void);
IROperand ir_operand_label(uint32_t id);
IROperand ir_operand_unit(void);

/* Add instruction to program */
bool ir_emit(IRProgram *program, IRInstruction instruction);

/* Helper functions */
const char *ir_opcode_to_string(IROpcode opcode);
void ir_print(const IRProgram *program);
IROperand ir_operand_function(const char *name);

#endif
