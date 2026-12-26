// 点位类型预设 — 现场使用者只维护采集变量 (方案 B 前后端分权)
// 设计: 每个预设把「用户填的少量字段」(设备/点位名/地址/周期) 自动展开为完整的
//       TagDefinition (operation / variables / finalType / coalesce / writeOperation),
//       使用者无需理解协议操作名、StartByteAddress、ByteCount、DBNumber、Area 等底层字段。
//       预设与内置只读协议一一对应; 新增协议时在 PRESETS 里补一份即可。
//       同时为每个协议与点位类型提供 hint 文案 (中文即 i18n key), 供 UI 在选择时显示提示。
//
// 纯函数模块, 无 Vue 依赖 — 供 VariablesPanel.vue 与 vitest 单测共用。

// 协议级提示 (中文即 i18n key)
const PROTOCOL_HINTS = {
  'modbus-tcp': 'Modbus TCP: 标准寄存器/线圈采集。寄存器号按 1 寄存器 = 2 字节自动换算为字节地址; 线圈/离散输入按字节地址 + 位偏移定位。',
  's7-1200': '西门子 S7-1200: 按 DB 数据块读写, 地址填字节偏移 (DBNumber=1、Area=132 即 DB1 已预设)。',
  'seer': '仙工 SEER 机器人: 按固定命令读取状态/位置/电量, 无需地址, 返回原始字节。',
  'mitsubishi-mc-3e': '三菱 MC 3E: 按 D 寄存器号采集, 1 寄存器 = 2 字节自动换算。',
  'omron-fins-tcp': '欧姆龙 FINS/TCP: 按字地址采集, 1 字 = 2 字节自动换算。',
  'twincat-ads': '倍福 TwinCAT ADS: 按字节偏移读取 IndexOffset。'
}

// 每个 preset:
//   key       唯一标识 (协议内)
//   label     中文显示名 (中文即 i18n key)
//   hint      点位类型说明 (中文即 i18n key), 选择时显示
//   operation 读操作名
//   finalType 数据类型
//   byteCount 读取字节数 (数值)
//   addressScale  用户「地址」到 StartByteAddress 的倍率 (Modbus 1 寄存器=2 字节 => 2)
//   addressUnit   地址输入框单位提示 (中文即 i18n key)
//   bitOffset 是否可填位偏移 (线圈/位)
//   extraVars 附加 variables (如 S7 的 DBNumber/Area)
//   coalesce  是否允许相邻合并 (默认 true; S7/SEER 等需 false)
//   writeOperation 可选的写操作名 (存在则可写)
//   noAddress 是否无需地址 (SEER 这类固定操作)
const PRESETS = {
  'modbus-tcp': [
    { key: 'hr-u16', label: '保持寄存器 (UInt16)', operation: 'ReadHoldingRegisters',
      hint: '读取保持寄存器, 按 16 位无符号整数解析; 可写 (单寄存器)。',
      finalType: 'UInt16', byteCount: 2, addressScale: 2, addressUnit: '寄存器号',
      writeOperation: 'WriteSingleRegister' },
    { key: 'hr-i32', label: '保持寄存器 (Int32)', operation: 'ReadHoldingRegisters',
      hint: '读取保持寄存器, 按 32 位有符号整数解析 (占 2 个寄存器); 可写 (多寄存器)。',
      finalType: 'Int32', byteCount: 4, addressScale: 2, addressUnit: '寄存器号',
      writeOperation: 'WriteMultipleRegisters' },
    { key: 'hr-f32', label: '保持寄存器 (Float)', operation: 'ReadHoldingRegisters',
      hint: '读取保持寄存器, 按 32 位 IEEE754 浮点数解析 (占 2 个寄存器); 可写 (多寄存器)。',
      finalType: 'Float', byteCount: 4, addressScale: 2, addressUnit: '寄存器号',
      writeOperation: 'WriteMultipleRegisters' },
    { key: 'hr-bytes', label: '保持寄存器 (字节块)', operation: 'ReadHoldingRegisters',
      hint: '读取连续保持寄存器的原始字节块, 字节数可自定义; 只读。',
      finalType: 'ByteArray', byteCount: 6, addressScale: 2, addressUnit: '寄存器号',
      byteCountEditable: true },
    { key: 'ir-u16', label: '输入寄存器 (UInt16)', operation: 'ReadInputRegisters',
      hint: '读取输入寄存器 (只读区), 按 16 位无符号整数解析。',
      finalType: 'UInt16', byteCount: 2, addressScale: 2, addressUnit: '寄存器号' },
    { key: 'coil', label: '线圈 (Bool)', operation: 'ReadCoils',
      hint: '读取线圈位, 按字节地址 + 字节内位偏移定位; 可写 (单线圈)。',
      finalType: 'Bool', byteCount: 1, addressScale: 1, addressUnit: '字节地址',
      bitOffset: true, writeOperation: 'WriteSingleCoil' },
    { key: 'di', label: '离散输入 (Bool)', operation: 'ReadDiscreteInputs',
      hint: '读取离散输入位 (只读), 按字节地址 + 字节内位偏移定位。',
      finalType: 'Bool', byteCount: 1, addressScale: 1, addressUnit: '字节地址',
      bitOffset: true }
  ],
  's7-1200': [
    { key: 'db-word', label: 'DB 字 (UInt16)', operation: 'ReadVarWord',
      hint: '读取 DB1 数据块的一个字 (16 位无符号整数, 2 字节); 可写。',
      finalType: 'UInt16', byteCount: 2, addressScale: 1, addressUnit: '字节偏移',
      extraVars: { DBNumber: 1, Area: 132 }, coalesce: false,
      writeOperation: 'WriteVarWord' },
    { key: 'db-dword', label: 'DB 双字 (Int32)', operation: 'ReadVarDWord',
      hint: '读取 DB1 数据块的双字 (32 位有符号整数, 占 4 字节); 可写。',
      finalType: 'Int32', byteCount: 4, addressScale: 1, addressUnit: '字节偏移',
      extraVars: { DBNumber: 1, Area: 132 }, coalesce: false,
      writeOperation: 'WriteVarDWord' },
    { key: 'db-real', label: 'DB 浮点 (Float)', operation: 'ReadVarReal',
      hint: '读取 DB1 数据块的浮点数 (32 位 IEEE754, 占 4 字节); 可写。',
      finalType: 'Float', byteCount: 4, addressScale: 1, addressUnit: '字节偏移',
      extraVars: { DBNumber: 1, Area: 132 }, coalesce: false,
      writeOperation: 'WriteVarReal' },
    { key: 'db-bit', label: 'DB 位 (Bool)', operation: 'ReadVarBit',
      hint: '读取 DB1 数据块的单个位, 按字节偏移 + 位偏移定位; 可写。',
      finalType: 'Bool', byteCount: 1, addressScale: 1, addressUnit: '字节偏移',
      bitOffset: true, extraVars: { DBNumber: 1, Area: 132 }, coalesce: false,
      writeOperation: 'WriteVarBit' }
  ],
  'seer': [
    { key: 'status', label: '机器人状态', operation: 'GetRobotStatus',
      hint: '读取机器人状态, 返回原始字节 (JSON 文本), 无需地址。',
      finalType: 'ByteArray', byteCount: 0, noAddress: true, coalesce: false },
    { key: 'position', label: '机器人位置', operation: 'GetPosition',
      hint: '读取机器人位置, 返回原始字节 (JSON 文本), 无需地址。',
      finalType: 'ByteArray', byteCount: 0, noAddress: true, coalesce: false },
    { key: 'battery', label: '电池电量', operation: 'GetBattery',
      hint: '读取电池电量, 返回原始字节, 无需地址。',
      finalType: 'ByteArray', byteCount: 0, noAddress: true, coalesce: false }
  ],
  'mitsubishi-mc-3e': [
    { key: 'd-word', label: 'D 寄存器 (UInt16)', operation: 'ReadDRegisters',
      hint: '读取 D 寄存器, 按 16 位无符号整数解析 (1 寄存器 = 2 字节)。',
      finalType: 'UInt16', byteCount: 2, addressScale: 2, addressUnit: '寄存器号' }
  ],
  'omron-fins-tcp': [
    { key: 'word', label: '字 (UInt16)', operation: 'ReadWordArea',
      hint: '读取字区, 按 16 位无符号整数解析 (1 字 = 2 字节)。',
      finalType: 'UInt16', byteCount: 2, addressScale: 2, addressUnit: '字地址' }
  ],
  'twincat-ads': [
    { key: 'offset', label: '偏移读取 (UInt16)', operation: 'ReadByOffset',
      hint: '按字节偏移读取 IndexOffset, 按 16 位无符号整数解析。',
      finalType: 'UInt16', byteCount: 2, addressScale: 1, addressUnit: '字节偏移' }
  ]
}

/** 取某协议的提示文案 (未知协议返回空串) */
export function protocolHint(protocol) {
  return PROTOCOL_HINTS[protocol] || ''
}

/** 取某协议可用的点位类型预设列表; 未知协议返回空数组 */
export function presetsForProtocol(protocol) {
  return PRESETS[protocol] ? PRESETS[protocol].slice() : []
}

/** 取某协议的某个预设 (未找到返回 null) */
export function findPreset(protocol, key) {
  const list = PRESETS[protocol] || []
  return list.find(p => p.key === key) || null
}

/**
 * 由预设 + 现场填写的少量字段, 构造完整 TagDefinition。
 * @param {object} preset   presetsForProtocol 返回的预设对象
 * @param {object} input
 *   deviceId    设备 id (必填)
 *   name        变量名 (必填, 调用方保证唯一)
 *   label       显示名 (可选)
 *   address     用户地址 (数值; noAddress 预设忽略)
 *   bitOffset   位偏移 (数值, 仅 bitOffset 预设使用)
 *   byteCount   字节数 (仅 byteCountEditable 预设可覆盖)
 *   scanRateMs  采集周期 (默认 2000)
 *   unit        单位 (可选)
 * @returns {object} 完整标签定义 (可直接放入 tags.json 的 tags 数组)
 */
export function buildTagFromPreset(preset, input) {
  if (!preset) throw new Error('preset is required')
  const tag = {
    name: input.name,
    label: input.label || input.name,
    deviceId: input.deviceId,
    operation: preset.operation,
    scanRateMs: Number(input.scanRateMs) > 0 ? Number(input.scanRateMs) : 2000,
    finalType: preset.finalType
  }
  if (input.unit) tag.unit = input.unit

  const variables = {}
  if (!preset.noAddress) {
    const scale = preset.addressScale || 1
    variables.StartByteAddress = Number(input.address || 0) * scale
    variables.ByteCount = (preset.byteCountEditable && Number(input.byteCount) > 0)
      ? Number(input.byteCount)
      : preset.byteCount
  }
  if (preset.extraVars) Object.assign(variables, preset.extraVars)
  if (Object.keys(variables).length) tag.variables = variables

  if (preset.bitOffset) {
    const bit = Number(input.bitOffset)
    if (Number.isFinite(bit) && bit >= 0) tag.bitOffset = bit
  }
  if (preset.coalesce === false) tag.coalesce = false
  if (preset.writeOperation) tag.writeOperation = preset.writeOperation
  return tag
}
