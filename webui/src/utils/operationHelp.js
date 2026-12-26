// 操作名说明 — 工程态「操作名」/「写操作」下拉的提示文案 (中文即 i18n key)
// 内置 6 份协议只读、操作名固定, 故在此集中维护每个操作的用途说明,
// 与 variableHelp.js / pointPresets.js 风格一致; 选中或展开下拉时供 UI 显示。
// 新增内置协议时在此补一份 operation → 说明 映射即可。

const OP_HINTS = {
  'modbus-tcp': {
    ReadCoils: '读线圈 (功能码 0x01): 按位读取, 返回 Bool, 按字节地址 + 位偏移定位。',
    ReadDiscreteInputs: '读离散输入 (0x02): 按位读取只读输入, 返回 Bool, 按字节地址 + 位偏移定位。',
    ReadHoldingRegisters: '读保持寄存器 (0x03): 读写区, 按 UInt16/Int32/Float/ByteArray 解析, 地址填寄存器号。',
    ReadInputRegisters: '读输入寄存器 (0x04): 只读区, 按 UInt16/Int32/Float 解析, 地址填寄存器号。',
    WriteSingleCoil: '写单个线圈 (0x05): 置单个 Bool 位。',
    WriteMultipleCoils: '写多个线圈 (0x0F): 连续写多个 Bool 位。',
    WriteSingleRegister: '写单个保持寄存器 (0x06): 写一个 16 位寄存器。',
    WriteMultipleRegisters: '写多个保持寄存器 (0x10): 连续写多个寄存器 (如 Int32/Float/字节块)。'
  },
  's7-1200': {
    ReadVarBit: '读位 (S7 0x03): 读取 DB/输入/输出/标志区的单个 Bool 位, 需 DBNumber/Area/字节偏移/位偏移。',
    ReadVarWord: '读字 (0x04): 读取 2 字节 UInt16, 需 DBNumber/Area/字节偏移。',
    ReadVarDWord: '读双字 (0x06): 读取 4 字节 Int32, 需 DBNumber/Area/字节偏移。',
    ReadVarReal: '读浮点 (0x08): 读取 4 字节 IEEE754 Float, 需 DBNumber/Area/字节偏移。',
    WriteVarBit: '写位: 写单个 Bool 位, 需 DBNumber/Area/字节偏移/位偏移/WriteValue。',
    WriteVarWord: '写字: 写 2 字节 UInt16, 需 DBNumber/Area/字节偏移/WriteValue。',
    WriteVarDWord: '写双字: 写 4 字节 Int32, 需 DBNumber/Area/字节偏移/WriteValue。',
    WriteVarReal: '写浮点: 写 4 字节 IEEE754 Float, 需 DBNumber/Area/字节偏移/WriteValue。'
  },
  'seer': {
    GetRobotStatus: '读取机器人状态: 按固定命令请求, 返回原始字节 (JSON 文本), 无需地址。',
    GetPosition: '读取机器人位置: 按固定命令请求, 返回原始字节 (JSON 文本), 无需地址。',
    GetBattery: '读取电池电量: 按固定命令请求, 返回原始字节, 无需地址。',
    SendJson: '下发 JSON 指令 (只写): 通过 Body 变量发送原始 JSON 请求体。'
  },
  'mitsubishi-mc-3e': {
    ReadDRegisters: '读 D 寄存器 (MC 3E 0x0401): 字元件, 1 字 = 2 字节, 按寄存器号换算字节地址。'
  },
  'omron-fins-tcp': {
    ReadWordArea: '读字区 (FINS 0x0101): 1 字 = 2 字节, 按字地址换算字节地址。'
  },
  'twincat-ads': {
    ReadByOffset: '按偏移读取 (ADS Read): 按 IndexOffset 字节偏移读取指定长度。'
  }
}

/** 取某协议下某操作名的说明 (中文即 i18n key; 未维护返回空串) */
export function operationHint(protocol, opName) {
  const byOp = OP_HINTS[protocol]
  return (byOp && byOp[opName]) || ''
}

/** 取某协议已维护说明的操作名清单 (供测试与文档核对) */
export function documentedOperations(protocol) {
  return OP_HINTS[protocol] ? Object.keys(OP_HINTS[protocol]) : []
}
