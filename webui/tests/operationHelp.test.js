import { describe, it, expect } from 'vitest'
import fs from 'node:fs'
import path from 'node:path'
import { fileURLToPath } from 'node:url'
import { operationHint, documentedOperations } from '../src/utils/operationHelp'

const ROOT = fileURLToPath(new URL('../../', import.meta.url))
const PROTO_DIR = path.join(ROOT, 'configs', 'protocols')

describe('operationHelp: 操作名用途说明', () => {
  const protocols = fs.readdirSync(PROTO_DIR)
    .filter(f => f.endsWith('.json'))
    .map(f => f.replace(/\.json$/, ''))

  it('内置协议的每个操作名都有说明, 且说明中的操作名真实存在于协议定义', () => {
    for (const proto of protocols) {
      const doc = JSON.parse(fs.readFileSync(path.join(PROTO_DIR, proto + '.json'), 'utf8'))
      const ops = Object.keys(doc.operations || {})
      expect(ops.length, `${proto} 应有 operations`).toBeGreaterThan(0)
      for (const op of ops) {
        expect(operationHint(proto, op), `${proto}/${op} 缺操作名说明`).toBeTruthy()
      }
    }
  })

  it('说明表未出现协议里不存在的操作名 (避免陈旧条目)', () => {
    for (const proto of protocols) {
      const doc = JSON.parse(fs.readFileSync(path.join(PROTO_DIR, proto + '.json'), 'utf8'))
      const ops = Object.keys(doc.operations || {})
      for (const name of documentedOperations(proto)) {
        expect(ops, `${proto} 说明表含不存在操作 ${name}`).toContain(name)
      }
    }
  })

  it('未知协议或操作名返回空串', () => {
    expect(operationHint('unknown', 'ReadHoldingRegisters')).toBe('')
    expect(operationHint('modbus-tcp', 'NoSuchOp')).toBe('')
    expect(documentedOperations('unknown')).toEqual([])
  })
})
