import test from 'node:test';
import assert from 'node:assert/strict';
import { inferenceDeadline, inferenceTimeouts } from '../src/inference.mjs';

test('timeouts default to 30/120/900 seconds and reject invalid values', () => {
  assert.deepEqual(inferenceTimeouts({}), { connect: 30, idle: 120, total: 900, renew: false });
  assert.equal(inferenceTimeouts({ BIBLIOTHECA_TOTAL_SECONDS: '1800' }).total, 1800);
  assert.equal(inferenceTimeouts({ BIBLIOTHECA_TOTAL_SECONDS: '1800' }, { total: 300 }).total, 300);
  for (const idle of [0, -1, 0.1, 86401, '1']) assert.throws(() => inferenceTimeouts({}, { idle }), /Invalid/);
  assert.throws(() => inferenceTimeouts({}, { renew: 'no' }), /Invalid/);
});

test('connection and idle deadlines are independent and progress renews idle', t => {
  t.mock.timers.enable({ apis: ['setTimeout'] });
  const tick = ms => t.mock.timers.tick(ms);
  const slow = new AbortController();
  const first = inferenceDeadline(slow, inferenceTimeouts({}));
  tick(30000);
  assert.equal(slow.signal.reason.code, 'timeout_connect');
  first.close();
  const connected = new AbortController();
  const next = inferenceDeadline(connected, inferenceTimeouts({}));
  next.connected();
  tick(119000);
  next.received();
  tick(119000);
  assert.equal(connected.signal.aborted, false);
  tick(1000);
  assert.equal(connected.signal.reason.code, 'timeout_idle');
  next.close();
});

for (const renew of [true, false]) {
  test(`total deadline with renew=${renew} during a long stream`, t => {
    t.mock.timers.enable({ apis: ['setTimeout'] });
    const controller = new AbortController();
    const deadline = inferenceDeadline(controller, inferenceTimeouts({}, { renew }));
    deadline.connected();
    for (let n = 0; n < 8; n++) {
      t.mock.timers.tick(100000);
      deadline.received();
    }
    t.mock.timers.tick(100000);
    assert.equal(controller.signal.aborted, !renew);
    if (!renew) assert.equal(controller.signal.reason.code, 'timeout_total');
    deadline.close();
    t.mock.timers.tick(1000000);
    assert.equal(controller.signal.aborted, !renew);
  });
}
