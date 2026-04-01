import test from 'node:test';
import assert from 'node:assert/strict';

import { evaluateCompositeExpression } from '../../modules/web_frontend/web/composite-parser/expression.js';

test('expression evaluator respects precedence and left associativity', () =>
{
  assert.equal(evaluateCompositeExpression('2 + 3 * 4'), 14);
  assert.equal(evaluateCompositeExpression('20 / 5 / 2'), 2);
  assert.equal(evaluateCompositeExpression('(2 + 3) * 4'), 20);
});

test('expression evaluator supports unary negation and built-ins', () =>
{
  assert.equal(evaluateCompositeExpression('-5 + 8'), 3);
  assert.equal(evaluateCompositeExpression('min(9, 4)'), 4);
  assert.equal(evaluateCompositeExpression('max(9, 4)'), 9);
  assert.equal(evaluateCompositeExpression('clamp(40, 0, 12)'), 12);
  assert.equal(evaluateCompositeExpression('abs(-12)'), 12);
});

test('expression evaluator supports device constants and parameter substitution', () =>
{
  const value = evaluateCompositeExpression('(6000 / breath_rate) / ms_per_tick', {
    breath_rate: 4,
    ms_per_tick: 25,
  });

  assert.equal(value, 60);
});

test('expression evaluator rejects unknown identifiers', () =>
{
  assert.throws(
    () => evaluateCompositeExpression('speed + missing', { speed: 4 }),
    /Unknown identifier 'missing'/
  );
});