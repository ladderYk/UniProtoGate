<script setup>
// 采集变量维护面板 — 现场使用者视图 (方案 B 前后端分权)
// 只暴露「采集变量」(tags 数组) 的增删改; 设备连接 / 韧性 / 管理面等工程态字段
// 由后端变量模式锁死, 界面仅以只读方式展示设备清单供选择。
// 现场填写 设备 + 点位类型预设 + 变量名/地址/周期, 由 pointPresets 自动展开为
// 完整 TagDefinition, 保存走 PUT /api/variables (只替换 tags 数组)。
import { ref, computed, onMounted } from 'vue'
import { ElMessage } from 'element-plus'
import PageHeader from './PageHeader.vue'
import { getVariables, saveVariables } from '../api'
import { t } from '../i18n'
import { refreshAll } from '../composables/useRuntimeStatus'
import { presetsForProtocol, findPreset, protocolHint, buildTagFromPreset } from '../utils/pointPresets'

const emit = defineEmits(['changed'])

const devices = ref([])
const tags = ref([])
const baseline = ref('')          // 上次保存的规范化文本, 判断是否 dirty
const loading = ref(false)
const saving = ref(false)
const errorLines = ref([])
const okMsg = ref('')

const dialogOpen = ref(false)
const editingIndex = ref(-1)      // -1 = 新增, >=0 = 编辑
const form = ref(blankForm())

function blankForm() {
  return {
    deviceId: '', presetKey: '', name: '', label: '',
    address: 0, bitOffset: 0, byteCount: 0,
    scanRateMs: 2000, unit: ''
  }
}

const deviceById = computed(() => {
  const m = {}
  for (const d of devices.value) m[d.id] = d
  return m
})
const curDevice = computed(() => deviceById.value[form.value.deviceId] || null)
const presets = computed(() => curDevice.value ? presetsForProtocol(curDevice.value.protocol) : [])
const curPreset = computed(() => findPreset(
  curDevice.value ? curDevice.value.protocol : '', form.value.presetKey))
const curProtocolHint = computed(() => curDevice.value ? protocolHint(curDevice.value.protocol) : '')
const curPresetHint = computed(() => curPreset.value ? (curPreset.value.hint || '') : '')

// 选中点位类型后, 预览将自动生成的底层字段 (让现场使用者看见预设替他填了什么)
const preview = computed(() => {
  if (!curPreset.value) return null
  return buildTagFromPreset(curPreset.value, {
    deviceId: form.value.deviceId || '?',
    name: form.value.name || '?',
    label: form.value.label || '',
    address: form.value.address,
    bitOffset: form.value.bitOffset,
    byteCount: form.value.byteCount,
    scanRateMs: form.value.scanRateMs,
    unit: form.value.unit
  })
})

const dirty = computed(() => JSON.stringify(tags.value) !== baseline.value)

function snapshot(arr) { return JSON.stringify(arr) }
function setTags(arr) {
  tags.value = arr
  baseline.value = snapshot(arr)
}

async function load() {
  loading.value = true
  errorLines.value = []
  try {
    const data = await getVariables()
    devices.value = data.devices || []
    setTags((data.tags || []).map(x => Object.assign({}, x)))
  } catch (e) {
    errorLines.value = [e.message]
  } finally {
    loading.value = false
  }
}

function openAdd() {
  editingIndex.value = -1
  form.value = blankForm()
  if (devices.value.length) form.value.deviceId = devices.value[0].id
  errorLines.value = []
  dialogOpen.value = true
}

function openEdit(idx) {
  const tag = tags.value[idx]
  editingIndex.value = idx
  const f = blankForm()
  f.deviceId = tag.deviceId || ''
  f.name = tag.name || ''
  f.label = tag.label || ''
  f.unit = tag.unit || ''
  f.scanRateMs = tag.scanRateMs || 2000
  // 反推点位类型预设: 优先 operation + finalType 匹配
  const dev = deviceById.value[f.deviceId]
  const list = dev ? presetsForProtocol(dev.protocol) : []
  const hit = list.find(p => p.operation === tag.operation && p.finalType === tag.finalType)
  f.presetKey = hit ? hit.key : (list[0] ? list[0].key : '')
  const vars = tag.variables || {}
  const scale = hit ? (hit.addressScale || 1) : 1
  f.address = (vars.StartByteAddress || 0) / scale
  f.bitOffset = tag.bitOffset || 0
  f.byteCount = vars.ByteCount || 0
  form.value = f
  errorLines.value = []
  dialogOpen.value = true
}

function onDeviceChange() {
  const list = presets.value
  form.value.presetKey = list.length ? list[0].key : ''
}

function submitForm() {
  const p = curPreset.value
  if (!p) { errorLines.value = [t('请先选择设备与点位类型')]; return }
  const f = form.value
  if (!f.name || !String(f.name).trim()) {
    errorLines.value = [t('请填写变量名')]
    return
  }
  // 名称唯一性检查 (排除自身)
  const nameUsed = tags.value.some((x, i) => x.name === f.name && i !== editingIndex.value)
  if (nameUsed) { errorLines.value = [t('变量名已存在: {n}', { n: f.name })]; return }

  try {
    const built = buildTagFromPreset(p, {
      deviceId: f.deviceId, name: String(f.name).trim(), label: String(f.label || f.name).trim(),
      address: f.address, bitOffset: f.bitOffset, byteCount: f.byteCount,
      scanRateMs: f.scanRateMs, unit: String(f.unit || '').trim()
    })
    const next = tags.value.slice()
    if (editingIndex.value >= 0) next[editingIndex.value] = built
    else next.push(built)
    tags.value = next
    dialogOpen.value = false
    errorLines.value = []
  } catch (e) {
    errorLines.value = [e.message]
  }
}

function removeTag(idx) {
  tags.value = tags.value.filter((_, i) => i !== idx)
}

function discard() {
  setTags((tags.value).map(x => Object.assign({}, x)))
  // 重新从服务端读取, 保证与磁盘一致
  load()
}

async function save() {
  saving.value = true
  errorLines.value = []
  okMsg.value = ''
  try {
    const r = await saveVariables(tags.value)
    setTags(tags.value.map(x => Object.assign({}, x)))
    okMsg.value = t('已保存 {n} 个采集变量并热重载', { n: (r && r.count) || tags.value.length })
    ElMessage.success(okMsg.value)
    await refreshAll()
    emit('changed')
  } catch (e) {
    const msg = e.message || ''
    errorLines.value = msg.split('\n').filter(s => s.trim() !== '')
    ElMessage.error(t('保存失败, 请检查下方校验提示'))
  } finally {
    saving.value = false
  }
}

// 表格列展示: 从 tag 反推地址与点位类型说明
function displayAddr(tag) {
  const vars = tag.variables || {}
  if (vars.StartByteAddress === undefined) return '—'
  let s = String(vars.StartByteAddress)
  if (tag.bitOffset !== undefined) s += ' / bit ' + tag.bitOffset
  return s
}
function displayType(tag) {
  const dev = deviceById.value[tag.deviceId]
  const list = dev ? presetsForProtocol(dev.protocol) : []
  const hit = list.find(p => p.operation === tag.operation && p.finalType === tag.finalType)
  return hit ? hit.label : (tag.operation + ' · ' + tag.finalType)
}

onMounted(load)
</script>

<template>
  <div class="vars-panel">
    <PageHeader
      :title="t('采集变量')"
      :desc="t('只维护采集点位; 设备连接与系统参数由工程态锁定, 保存后自动热重载')"
    >
      <template #meta>
        <span>{{ t('{n} 个设备 · {m} 个变量', { n: devices.length, m: tags.length }) }}</span>
        <span v-if="dirty" class="dirty-mark">{{ t('未保存') }}</span>
      </template>
      <template #actions>
        <button class="btn primary small" :disabled="loading" @click="openAdd">
          {{ t('新增变量') }}
        </button>
        <button class="btn small" :disabled="!dirty || saving" @click="discard">
          {{ t('放弃修改') }}
        </button>
        <button class="btn primary small" :disabled="!dirty || saving" @click="save">
          {{ saving ? t('保存中…') : t('保存') }}
        </button>
      </template>
    </PageHeader>

    <div v-if="errorLines.length" class="msg err">
      <template v-if="errorLines.length > 1">
        <b>{{ t('校验失败, 共 {n} 项:', { n: errorLines.length }) }}</b>
        <ol><li v-for="(line, i) in errorLines" :key="i">{{ line }}</li></ol>
      </template>
      <span v-else>{{ errorLines[0] }}</span>
    </div>
    <div v-if="okMsg" class="msg ok">{{ okMsg }}</div>

    <div class="table-wrap">
      <table class="vars-table">
        <thead>
          <tr>
            <th>{{ t('变量名') }}</th>
            <th>{{ t('标签') }}</th>
            <th>{{ t('设备') }}</th>
            <th>{{ t('点位类型') }}</th>
            <th>{{ t('地址') }}</th>
            <th>{{ t('周期 (ms)') }}</th>
            <th class="ops">{{ t('操作') }}</th>
          </tr>
        </thead>
        <tbody>
          <tr v-for="(tag, i) in tags" :key="tag.name">
            <td class="mono">{{ tag.name }}</td>
            <td>{{ tag.label || '—' }}</td>
            <td>{{ tag.deviceId }}</td>
            <td>{{ displayType(tag) }}</td>
            <td class="mono">{{ displayAddr(tag) }}</td>
            <td>{{ tag.scanRateMs }}</td>
            <td class="ops">
              <button class="link-btn" @click="openEdit(i)">{{ t('编辑') }}</button>
              <button class="link-btn danger" @click="removeTag(i)">{{ t('删除') }}</button>
            </td>
          </tr>
          <tr v-if="!tags.length">
            <td colspan="7" class="empty">{{ t('暂无采集变量, 点击「新增变量」开始') }}</td>
          </tr>
        </tbody>
      </table>
    </div>

    <el-dialog v-model="dialogOpen" :title="editingIndex >= 0 ? t('编辑采集变量') : t('新增采集变量')"
               width="520px" destroy-on-close>
      <el-form label-width="120px" class="var-form">
        <el-form-item :label="t('设备')">
          <el-select v-model="form.deviceId" style="width: 100%" @change="onDeviceChange">
            <el-option v-for="d in devices" :key="d.id" :label="d.id + ' (' + d.protocol + ')'"
                       :value="d.id" />
          </el-select>
          <div v-if="curProtocolHint" class="hint-box">{{ t(curProtocolHint) }}</div>
        </el-form-item>
        <el-form-item :label="t('点位类型')">
          <el-select v-model="form.presetKey" style="width: 100%">
            <el-option v-for="p in presets" :key="p.key" :label="t(p.label)" :value="p.key" />
          </el-select>
          <div v-if="curPresetHint" class="hint-box">{{ t(curPresetHint) }}</div>
        </el-form-item>
        <el-form-item :label="t('变量名')">
          <el-input v-model="form.name" :placeholder="t('例如 PLC-001.Temp')" />
        </el-form-item>
        <el-form-item :label="t('标签')">
          <el-input v-model="form.label" :placeholder="t('可选, 显示用名称')" />
        </el-form-item>
        <el-form-item v-if="curPreset && !curPreset.noAddress"
                      :label="t(curPreset.addressUnit || '地址')">
          <el-input-number v-model="form.address" :min="0" :controls="false" style="width: 100%" />
        </el-form-item>
        <el-form-item v-if="curPreset && curPreset.bitOffset" :label="t('位偏移')">
          <el-input-number v-model="form.bitOffset" :min="0" :max="7" :controls="false" style="width: 100%" />
        </el-form-item>
        <el-form-item v-if="curPreset && curPreset.byteCountEditable" :label="t('字节数')">
          <el-input-number v-model="form.byteCount" :min="1" :controls="false" style="width: 100%" />
        </el-form-item>
        <el-form-item :label="t('周期 (ms)')">
          <el-input-number v-model="form.scanRateMs" :min="100" :step="100" style="width: 100%" />
        </el-form-item>
        <el-form-item :label="t('单位')">
          <el-input v-model="form.unit" :placeholder="t('可选, 例如 ℃ / %')" />
        </el-form-item>
      </el-form>
      <div v-if="preview" class="preview-box">
        <div class="preview-title">{{ t('自动生成的操作与参数 (无需手填)') }}</div>
        <div class="preview-row"><code>operation</code> = {{ preview.operation }}</div>
        <div class="preview-row"><code>finalType</code> = {{ preview.finalType }}</div>
        <div v-if="preview.variables" class="preview-row">
          <code>variables</code> = {{ JSON.stringify(preview.variables) }}
        </div>
        <div v-if="preview.bitOffset !== undefined" class="preview-row">
          <code>bitOffset</code> = {{ preview.bitOffset }}
        </div>
        <div v-if="preview.writeOperation" class="preview-row">
          <code>writeOperation</code> = {{ preview.writeOperation }}
        </div>
      </div>
      <div v-if="errorLines.length" class="msg err">{{ errorLines.join('; ') }}</div>
      <template #footer>
        <button class="btn small" @click="dialogOpen = false">{{ t('取消') }}</button>
        <button class="btn primary small" @click="submitForm">{{ t('确定') }}</button>
      </template>
    </el-dialog>
  </div>
</template>

<style scoped>
.vars-panel { display: flex; flex-direction: column; min-height: 0; flex: 1; }
.msg { padding: 8px 14px; border-radius: var(--mp-radius-sm); font-size: var(--mp-fs-sm); margin-bottom: 12px; flex-shrink: 0; }
.msg.err { background: var(--mp-err-soft); color: var(--mp-err-ink); }
.msg.ok { background: var(--mp-ok-soft); color: var(--mp-ok-ink); }
.msg ol { margin: 6px 0 0; padding-left: 20px; }
.dirty-mark { color: var(--mp-accent); font-weight: 600; }
.table-wrap { flex: 1; min-height: 0; overflow: auto; border: 1px solid var(--mp-border); border-radius: var(--mp-radius-sm); }
.vars-table { width: 100%; border-collapse: collapse; font-size: var(--mp-fs-sm); }
.vars-table th, .vars-table td { padding: 9px 12px; text-align: left; border-bottom: 1px solid var(--mp-border); }
.vars-table th { background: var(--mp-surface); color: var(--mp-muted); font-weight: 600; position: sticky; top: 0; }
.vars-table .mono { font-family: ui-monospace, SFMono-Regular, Consolas, monospace; }
.vars-table .ops { white-space: nowrap; width: 1%; }
.vars-table .empty { text-align: center; color: var(--mp-muted); padding: 28px; }
.link-btn { border: 0; background: none; color: var(--mp-accent); cursor: pointer; padding: 0 6px; font-size: var(--mp-fs-sm); }
.link-btn.danger { color: var(--mp-err-ink); }
.btn { padding: 6px 14px; border: 1px solid var(--mp-border); border-radius: var(--mp-radius-sm); background: transparent; color: var(--mp-ink); font-size: var(--mp-fs-sm); cursor: pointer; }
.btn.small { padding: 5px 12px; }
.btn.primary { background: var(--mp-accent); border-color: var(--mp-accent); color: #fff; }
.btn:disabled { opacity: .5; cursor: not-allowed; }
.var-form .el-form-item { margin-bottom: 14px; }
.hint-box {
  margin-top: 6px;
  padding: 6px 10px;
  border-radius: var(--mp-radius-sm);
  background: var(--mp-info-soft);
  color: var(--mp-info-ink);
  font-size: var(--mp-fs-xs);
  line-height: 1.55;
}
.preview-box {
  margin-top: 4px;
  padding: 10px 12px;
  border: 1px dashed var(--mp-border);
  border-radius: var(--mp-radius-sm);
  background: var(--mp-surface);
  font-size: var(--mp-fs-xs);
  line-height: 1.7;
}
.preview-title { color: var(--mp-muted); font-weight: 600; margin-bottom: 4px; }
.preview-row code { color: var(--mp-accent); font-family: var(--mp-font-mono); }
</style>
