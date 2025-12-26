#ifndef CPU_H
#define CPU_H

#include <cstdint>
#include <unordered_map>
#include <vector>
#include <string>
#include <sstream>

enum Register {
    REG_RAX, REG_RCX, REG_RDX, REG_RBX,
    REG_RSP, REG_RBP, REG_RSI, REG_RDI,
    REG_R8,  REG_R9,  REG_R10, REG_R11,
    REG_R12, REG_R13, REG_R14, REG_NONE
};

struct ConditionCodes {
    bool OF = false; // 溢出
    bool SF = false; // 符号
    bool ZF = true;  // 零
};

enum Status {
    STAT_AOK = 1, // 正常
    STAT_HLT = 2, // 暂停
    STAT_ADR = 3, // 地址错误
    STAT_INS = 4  // 指令错误
};

struct InstructionState {
    ConditionCodes cc;
    std::unordered_map<uint64_t, int64_t> mem;
    uint64_t pc;
    std::unordered_map<Register, int64_t> regs;
    Status stat;
};

class Simulator {
public:
    Simulator();
    
    void loadProgram();
    void run();

private:

    uint8_t fetch();
    void decode();
    void execute();
    void memoryAccess();
    void writeBack();
    void updatePC();
    void logState();
    std::string stateToJson(const InstructionState& state);
    std::string generateFinalJson();

    int64_t readMemory(uint64_t addr);
    void writeMemory(uint64_t addr, int64_t value);
    Register decodeReg(uint8_t regCode);
    std::string getRegName(Register reg);
    bool checkCondition(); // 检查跳转/条件移动的条件
    bool isValidAddress(uint64_t addr); // 检查地址是否有效
    
    uint64_t PC; 
    std::unordered_map<Register, int64_t> regs;
    std::unordered_map<uint64_t, uint8_t> mem; 
    ConditionCodes cc; // 溢出、符号、零标志
    Status stat;

    uint8_t opcode;                 // 当前操作码
    uint8_t ifun;                   // 指令功能码
    Register rA, rB;                // 指令寄存器操作数
    int64_t valC;                   // 指令常量操作数（偏移/目标/立即数）
    int64_t valA, valB;             // 译码阶段读取的寄存器值
    int64_t valE;                   // 执行阶段结果（有效地址/运算结果）
    int64_t valM;                   // 访存阶段结果（内存读取值）
    uint64_t nextPC;                // 下一条指令地址

    // 输出日志（存储每条指令的状态）
    std::vector<InstructionState> log;
    uint64_t currentInstrAddr;
};

#endif
