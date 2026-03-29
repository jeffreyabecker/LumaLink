function isDigit(character)
{
  return character >= '0' && character <= '9';
}

function isIdentifierStart(character)
{
  return /[A-Za-z_]/.test(character);
}

function isIdentifierPart(character)
{
  return /[A-Za-z0-9_]/.test(character);
}

function tokenizeExpression(expression)
{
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
  constructor(tokens)
  {
    this.tokens = tokens;
    this.index = 0;
  }

  parse()
  {
    const expression = this.parseAdditive();
    if (!this.isAtEnd())
    {
      throw new Error(`Unexpected token '${this.peek().value}'.`);
    }

    return expression;
  }

  parseAdditive()
  {
    let node = this.parseMultiplicative();

    while (this.match('+', '-'))
    {
      const operator = this.previous().kind;
      const right = this.parseMultiplicative();
      node = { type: 'binary', operator, left: node, right };
    }

    return node;
  }

  parseMultiplicative()
  {
    let node = this.parseUnary();

    while (this.match('*', '/'))
    {
      const operator = this.previous().kind;
      const right = this.parseUnary();
      node = { type: 'binary', operator, left: node, right };
    }

    return node;
  }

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

  match(...kinds)
  {
    if (!this.check(...kinds))
    {
      return false;
    }

    this.index += 1;
    return true;
  }

  check(...kinds)
  {
    if (this.isAtEnd())
    {
      return false;
    }

    return kinds.includes(this.peek().kind);
  }

  consume(kind, message)
  {
    if (this.check(kind))
    {
      this.index += 1;
      return this.previous();
    }

    throw new Error(message);
  }

  isAtEnd()
  {
    return this.index >= this.tokens.length;
  }

  peek()
  {
    return this.tokens[this.index];
  }

  previous()
  {
    return this.tokens[this.index - 1];
  }
}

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
      throw new Error(`Unsupported function '${name}'.`);
  }
}

function evaluateNode(node, context)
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
      return -evaluateNode(node.operand, context);

    case 'binary':
    {
      const left = evaluateNode(node.left, context);
      const right = evaluateNode(node.right, context);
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
      return callBuiltIn(node.name, node.args.map((arg) => evaluateNode(arg, context)));

    default:
      throw new Error(`Unsupported node type '${node.type}'.`);
  }
}

function collectNodeIdentifiers(node, identifiers)
{
  switch (node.type)
  {
    case 'identifier':
      identifiers.add(node.name);
      return identifiers;

    case 'unary':
      return collectNodeIdentifiers(node.operand, identifiers);

    case 'binary':
      collectNodeIdentifiers(node.left, identifiers);
      collectNodeIdentifiers(node.right, identifiers);
      return identifiers;

    case 'call':
      for (const arg of node.args)
      {
        collectNodeIdentifiers(arg, identifiers);
      }
      return identifiers;

    default:
      return identifiers;
  }
}

export function parseCompositeExpression(expression)
{
  if (typeof expression !== 'string' || expression.trim().length === 0)
  {
    throw new Error('Expression must be a non-empty string.');
  }

  const parser = new ExpressionParser(tokenizeExpression(expression));
  return parser.parse();
}

export function collectExpressionIdentifiers(ast)
{
  return collectNodeIdentifiers(ast, new Set());
}

export function evaluateParsedExpression(ast, context = {})
{
  return evaluateNode(ast, context);
}

export function evaluateCompositeExpression(expression, context = {})
{
  return evaluateParsedExpression(parseCompositeExpression(expression), context);
}