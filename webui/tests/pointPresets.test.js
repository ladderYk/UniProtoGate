import { describe, it, expect } from 'vitest'
import { presetsForProtocol, findPreset, protocolHint, buildTagFromPreset } from '../src/utils/pointPresets'

describe('pointPresets: 协议预设目录', () => {
  it('内置协议均有预设, 未知协议为空', () => {
    expect(presetsForProtocol('modbus-tcp').length).toBeGreaterThan(0)
    expect(presetsForProtocol('s7-1200').length).toBeGreaterThan(0)
    expect(presetsForProtocol('seer').length).toBeGreaterThan(0)
    expect(presetsForProtocol('no-such-protocol')).toEqual([])
  })

  it('findPreset 按协议+key 精确查找', () => {
    expect(findPreset('modbus-tcp', 'hr-u16').operation).toBe('ReadHoldingRegisters')
    expect(findPreset('modbus-tcp', 'missing')).toBeNull()
    expect(findPreset('unknown', 'hr-u16')).toBeNull()
  })

  it('每个内置协议都有提示文案, 未知协议为空', () => {
    for (const p of ['modbus-tcp', 's7-1200', 'seer', 'mitsubishi-mc-3e', 'omron-fins-tcp', 'twincat-ads']) {
      expect(protocolHint(p).length).toBeGreaterThan(0)
    }
    expect(protocolHint('unknown')).toBe('')
  })

  it('每个点位类型预设都有 hint 文案', () => {
    for (const p of ['modbus-tcp', 's7-1200', 'seer', 'mitsubishi-mc-3e', 'omron-fins-tcp', 'twincat-ads']) {
      for (const preset of presetsForProtocol(p)) {
        expect(preset.hint, `${p}/${preset.key} 缺 hint`).toBeTruthy()
      }
    }
  })
})

describe('pointPresets: 由预设展开完整 TagDefinition', () => {
  it('Modbus 保持寄存器: 寄存器号 ×2 得 StartByteAddress, 带写操作', () => {
    const p = findPreset('modbus-tcp', 'hr-u16')
    const tag = buildTagFromPreset(p, {
      deviceId: 'PLC-001', name: 'PLC-001.HR100', label: '保持寄存器 100',
      address: 100, scanRateMs: 2000
    })
    expect(tag).toEqual({
      name: 'PLC-001.HR100', label: '保持寄存器 100', deviceId: 'PLC-001',
      operation: 'ReadHoldingRegisters', scanRateMs: 2000, finalType: 'UInt16',
      variables: { StartByteAddress: 200, ByteCount: 2 },
      writeOperation: 'WriteSingleRegister'
    })
  })

  it('Modbus 线圈: 支持位偏移', () => {
    const p = findPreset('modbus-tcp', 'coil')
    const tag = buildTagFromPreset(p, {
      deviceId: 'PLC-001', name: 'PLC-001.Coil3', address: 0, bitOffset: 3
    })
    expect(tag.variables).toEqual({ StartByteAddress: 0, ByteCount: 1 })
    expect(tag.bitOffset).toBe(3)
    expect(tag.finalType).toBe('Bool')
    expect(tag.writeOperation).toBe('WriteSingleCoil')
  })

  it('S7 DB 字: 附加 DBNumber/Area, coalesce=false', () => {
    const p = findPreset('s7-1200', 'db-word')
    const tag = buildTagFromPreset(p, {
      deviceId: 'PLC_1200', name: 'PLC_1200.DBW0', address: 0
    })
    expect(tag.variables).toEqual({ StartByteAddress: 0, ByteCount: 2, DBNumber: 1, Area: 132 })
    expect(tag.coalesce).toBe(false)
    expect(tag.writeOperation).toBe('WriteVarWord')
  })

  it('SEER 固定操作: 无地址变量', () => {
    const p = findPreset('seer', 'status')
    const tag = buildTagFromPreset(p, { deviceId: 'AGV1', name: 'AGV1.Status' })
    expect(tag.variables).toBeUndefined()
    expect(tag.operation).toBe('GetRobotStatus')
    expect(tag.finalType).toBe('ByteArray')
    expect(tag.coalesce).toBe(false)
  })

  it('字节块预设可覆盖 ByteCount', () => {
    const p = findPreset('modbus-tcp', 'hr-bytes')
    const tag = buildTagFromPreset(p, {
      deviceId: 'PLC-001', name: 'PLC-001.Block', address: 30, byteCount: 6
    })
    expect(tag.variables).toEqual({ StartByteAddress: 60, ByteCount: 6 })
    expect(tag.finalType).toBe('ByteArray')
  })

  it('默认采集周期 2000ms, unit 仅在非空时出现', () => {
    const p = findPreset('seer', 'battery')
    const tag = buildTagFromPreset(p, { deviceId: 'AGV1', name: 'AGV1.Bat', unit: '%' })
    expect(tag.scanRateMs).toBe(2000)
    expect(tag.unit).toBe('%')
    const tag2 = buildTagFromPreset(p, { deviceId: 'AGV1', name: 'AGV1.Bat2' })
    expect(tag2.unit).toBeUndefined()
  })

  it('缺少 preset 抛错', () => {
    expect(() => buildTagFromPreset(null, {})).toThrow()
  })
})
