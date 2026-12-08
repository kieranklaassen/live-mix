import { spawnSync } from 'node:child_process'

const host = 'native/host/test/host.test.mjs'
const link = 'native/host/test/link.test.mjs'
const audioUnit = '^hosts an Audio Unit$'

function run(timeout, ...args) {
  const result = spawnSync(process.execPath, ['--test', `--test-timeout=${timeout}`, ...args], {
    stdio: 'inherit',
  })
  if (result.error) throw result.error
  if (result.status !== 0) process.exit(result.status ?? 1)
}

if (process.platform === 'darwin') {
  // Node applies its timeout to a whole test file. Scanning a workstation's
  // Audio Unit registry can take over a minute even before processing audio.
  run(60000, `--test-skip-pattern=${audioUnit}`, host, link)
  run(120000, `--test-name-pattern=${audioUnit}`, host)
} else {
  run(60000, host, link)
}
