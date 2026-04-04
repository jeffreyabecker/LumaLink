/**
 * @typedef {{ kind: 'number' | 'identifier' | '+' | '-' | '*' | '/' | '(' | ')' | ',', value: string }} ExpressionToken
 */

/**
 * @typedef {{ type: 'number', value: number }} NumberExpressionNode
 */

/**
 * @typedef {{ type: 'identifier', name: string }} IdentifierExpressionNode
 */

/**
 * @typedef {{ type: 'unary', operator: '-', operand: ExpressionNode }} UnaryExpressionNode
 */

/**
 * @typedef {{ type: 'binary', operator: '+' | '-' | '*' | '/', left: ExpressionNode, right: ExpressionNode }} BinaryExpressionNode
 */

/**
 * @typedef {{ type: 'call', name: string, args: Array<ExpressionNode> }} CallExpressionNode
 */

/**
 * @typedef {NumberExpressionNode | IdentifierExpressionNode | UnaryExpressionNode | BinaryExpressionNode | CallExpressionNode} ExpressionNode
 */

/**
 * @typedef {Record<string, number>} ExpressionContext
 */

/**
 * @param {string} character
 * @returns {boolean}
 */
function isDigit(character)
{
  return character >= '0' && character <= '9';
}

/**
 * @param {string} character
 * @returns {boolean}
 */
function isIdentifierStart(character)
{
  return /[A-Za-z_]/.test(character);
}

/**
 * @param {string} character
 * @returns {boolean}
 */
function isIdentifierPart(character)
{
  return /[A-Za-z0-9_]/.test(character);
}

/**
 * @param {string} expression
 * @returns {Array<ExpressionToken>}
 */
function tokenizeExpression(expression)
{
  /** @type {Array<ExpressionToken>} */
  const tokens = [];
  let index = 0;

  while (index < expression.length)
  {
    const character = expression[index];

    if (/\s/.test(character))
    {
      index += 1;
      continue;
    }

    if (isDigit(character) || (character === '.' && isDigit(expression[index + 1] ?? '')))
    {
      const start = index;
      let seenDot = character === '.';
      index += 1;

      while (index < expression.length)
      {
        const nextCharacter = expression[index];
        if (nextCharacter === '.')
        {
          if (seenDot)
          {
            break;
          }

          seenDot = true;
          index += 1;
          continue;
        }

        if (!isDigit(nextCharacter))
        {
          break;
        }

        index += 1;
      }

      tokens.push({ kind: 'number', value: expression.slice(start, index) });
      continue;
    }

    if (isIdentifierStart(character))
    {
      const start = index;
      index += 1;

      while (index < expression.length && isIdentifierPart(expression[index]))
      {
        index += 1;
      }

      tokens.push({ kind: 'identifier', value: expression.slice(start, index) });
      continue;
    }

    if ('+-*/(),'.includes(character))
    {
      tokens.push({ kind: character, value: character });
      index += 1;
      continue;
    }

    throw new Error(`Unexpected token '${character}' in expression.`);
  }

  return tokens;
}

class ExpressionParser
{
  /**
   * @param {Array<ExpressionToken>} tokens
   */
  constructor(tokens)
  {
    /** @type {Array<ExpressionToken>} */
    this.tokens = tokens;
    /** @type {number} */
    this.index = 0;
  }

  /**
   * @returns {ExpressionNode}
   */
  parse()
  {
    const expression = this.parseAdditive();
    if (!this.isAtEnd())
    {
      throw new Error(`Unexpected token '${this.peek().value}'.`);
    }

    return expression;
  }

  /**
   * @returns {ExpressionNode}
   */
  parseAdditive()
  {
    /** @type {ExpressionNode} */
    let node = this.parseMultiplicative();

    while (this.match('+', '-'))
    {
      const operator = this.previous().kind;
      const right = this.parseMultiplicative();
      node = { type: 'binary', operator, left: node, right };
    }

    return node;
  }

  /**
   * @returns {ExpressionNode}
   */
  parseMultiplicative()
  {
    /** @type {ExpressionNode} */
    let node = this.parseUnary();

    while (this.match('*', '/'))
    {
      const operator = this.previous().kind;
      const right = this.parseUnary();
      node = { type: 'binary', operator, left: node, right };
    }

    return node;
  }

  /**
   * @returns {ExpressionNode}
   */
  parseUnary()
  {
    if (this.match('-'))
    {
      return {
        type: 'unary',
        operator: '-',
        operand: this.parseUnary(),
      };
    }

    return this.parsePrimary();
  }

  /**
   * @returns {ExpressionNode}
   */
  parsePrimary()
  {
    if (this.match('number'))
    {
      return {
        type: 'number',
        value: Number.parseFloat(this.previous().value),
      };
    }

    if (this.match('identifier'))
    {
      const identifier = this.previous().value;
      if (this.match('('))
      {
        const args = [];
        if (!this.check(')'))
        {
          do
          {
            args.push(this.parseAdditive());
          }
          while (this.match(','));
        }

        this.consume(')', 'Expected closing parenthesis after function arguments.');
        return {
          type: 'call',
          name: identifier,
          args,
        };
      }

      return {
        type: 'identifier',
        name: identifier,
      };
    }

    if (this.match('('))
    {
      const expression = this.parseAdditive();
      this.consume(')', 'Expected closing parenthesis.');
      return expression;
    }

    throw new Error('Expected a number, identifier, or parenthesized expression.');
  }

  /**
   * @param {...ExpressionToken['kind']} kinds
   * @returns {boolean}
   */
  match(...kinds)
  {
    if (!this.check(...kinds))
    {
      return false;
    }

    this.index += 1;
    return true;
  }

  /**
   * @param {...ExpressionToken['kind']} kinds
   * @returns {boolean}
   */
  check(...kinds)
  {
    if (this.isAtEnd())
    {
      return false;
    }

    return kinds.includes(this.peek().kind);
  }

  /**
   * @param {ExpressionToken['kind']} kind
   * @param {string} message
   * @returns {ExpressionToken}
   */
  consume(kind, message)
  {
    if (this.check(kind))
    {
      this.index += 1;
      return this.previous();
    }

    throw new Error(message);
  }

  /**
   * @returns {boolean}
   */
  isAtEnd()
  {
    return this.index >= this.tokens.length;
  }

  /**
   * @returns {ExpressionToken}
   */
  peek()
  {
    return this.tokens[this.index];
  }

  /**
   * @returns {ExpressionToken}
   */
  previous()
  {
    return this.tokens[this.index - 1];
  }
}

/**
 * @param {string} name
 * @param {Array<number>} args
 * @returns {number}
 */
function callBuiltIn(name, args)
{
  switch (name)
  {
    case 'min':
      if (args.length !== 2)
      {
        throw new Error('min() expects exactly 2 arguments.');
      }

      return Math.min(args[0], args[1]);

    case 'max':
      if (args.length !== 2)
      {
        throw new Error('max() expects exactly 2 arguments.');
      }

      return Math.max(args[0], args[1]);

    case 'clamp':
      if (args.length !== 3)
      {
        throw new Error('clamp() expects exactly 3 arguments.');
      }

      return Math.min(Math.max(args[0], args[1]), args[2]);

    case 'abs':
      if (args.length !== 1)
      {
        throw new Error('abs() expects exactly 1 argument.');
      }

      return Math.abs(args[0]);

    default:
      throw new Error(`Unknown function '${name}'.`);
  }
}

/**
 * @param {ExpressionNode} node
 * @param {ExpressionContext} context
 * @returns {number}
 */
function evaluateExpressionNode(node, context)
{
  switch (node.type)
  {
    case 'number':
      return node.value;

    case 'identifier':
      if (!Object.prototype.hasOwnProperty.call(context, node.name))
      {
        throw new Error(`Unknown identifier '${node.name}'.`);
      }

      return Number(context[node.name]);

    case 'unary':
      return -evaluateExpressionNode(node.operand, context);

    case 'binary':
    {
      const left = evaluateExpressionNode(node.left, context);
      const right = evaluateExpressionNode(node.right, context);

      switch (node.operator)
      {
        case '+': return left + right;
        case '-': return left - right;
        case '*': return left * right;
        case '/': return left / right;
        default: throw new Error(`Unsupported operator '${node.operator}'.`);
      }
    }

    case 'call':
      return callBuiltIn(node.name, node.args.map((arg) => evaluateExpressionNode(arg, context)));

    default:
      throw new Error(`Unsupported node type '${node.type}'.`);
  }
}

/**
 * @param {ExpressionNode} node
 * @param {Set<string>} into
 * @returns {void}
 */
function collectIdentifiers(node, into)
{
  switch (node.type)
  {
    case 'identifier':
      into.add(node.name);
      return;

    case 'binary':
      collectIdentifiers(node.left, into);
      collectIdentifiers(node.right, into);
      return;

    case 'unary':
      collectIdentifiers(node.operand, into);
      return;

    case 'call':
      node.args.forEach((arg) => collectIdentifiers(arg, into));
      return;

    default:
      return;
  }
}

/**
 * @param {string} expression
 * @returns {ExpressionNode}
 */
export function parseCompositeExpression(expression)
{
  return new ExpressionParser(tokenizeExpression(String(expression ?? ''))).parse();
}

/**
 * @param {ExpressionNode} expressionTree
 * @returns {Set<string>}
 */
export function collectExpressionIdentifiers(expressionTree)
{
  const identifiers = new Set();
  collectIdentifiers(expressionTree, identifiers);
  return identifiers;
}

/**
 * @param {string} expression
 * @param {ExpressionContext=} context
 * @returns {number}
 */
export function evaluateCompositeExpression(expression, context = {})
{
  return evaluateExpressionNode(parseCompositeExpression(expression), context);
}