#include "interpreter.h"
#include <cctype>
#include <cmath>
#include <iostream>
#include <functional>
#include <sstream>
#include <algorithm>

// ────────────────────── exceptions ──────────────────────
struct RuntimeError : std::exception
{
    explicit RuntimeError(const char *msg) : m_(msg) {}
    const char *what() const noexcept override { return m_; }

private:
    const char *m_;
};
struct BreakEx : std::exception
{
};
struct ContEx : std::exception
{
};
struct RetEx : std::exception
{
    Value v;
    explicit RetEx(Value x) : v(std::move(x)) {}
};

// ────────────────────── AST ctors ───────────────────────
LiteralExpr::LiteralExpr() : kind(Kind::NIL) {}
LiteralExpr::LiteralExpr(double v) : kind(Kind::NUM), num(v) {}
LiteralExpr::LiteralExpr(bool b) : kind(Kind::BOOL), boolean(b) {}
LiteralExpr::LiteralExpr(std::string s) : kind(Kind::STR), str(std::move(s)) {}

VariableExpr::VariableExpr(std::string n) : name(std::move(n)) {}
ListExpr::ListExpr(std::vector<std::unique_ptr<Expr>> e) : elems(std::move(e)) {}
IndexExpr::IndexExpr(std::unique_ptr<Expr> o, std::unique_ptr<Expr> i)
    : obj(std::move(o)), idx(std::move(i)) {}
UnaryExpr::UnaryExpr(TokenType o, std::unique_ptr<Expr> r) : op(o), right(std::move(r)) {}
BinaryExpr::BinaryExpr(std::unique_ptr<Expr> l, TokenType o, std::unique_ptr<Expr> r)
    : left(std::move(l)), op(o), right(std::move(r)) {}
CallExpr::CallExpr(std::unique_ptr<Expr> c, std::vector<std::unique_ptr<Expr>> a)
    : callee(std::move(c)), args(std::move(a)) {}
FunctionExpr::FunctionExpr(std::vector<std::string> p, std::unique_ptr<BlockStmt> b)
    : params(std::move(p)), body(std::move(b)) {}
ExprStmt::ExprStmt(std::unique_ptr<Expr> e) : expr(std::move(e)) {}
ReturnStmt::ReturnStmt(std::unique_ptr<Expr> v) : value(std::move(v)) {}
BlockStmt::BlockStmt(std::vector<std::unique_ptr<Stmt>> s) : stmts(std::move(s)) {}
IfStmt::IfStmt(std::unique_ptr<Expr> c, std::unique_ptr<BlockStmt> t, std::unique_ptr<BlockStmt> e)
    : cond(std::move(c)), thenB(std::move(t)), elseB(std::move(e)) {}
WhileStmt::WhileStmt(std::unique_ptr<Expr> c, std::unique_ptr<BlockStmt> b)
    : cond(std::move(c)), body(std::move(b)) {}
ForStmt::ForStmt(std::string v, std::unique_ptr<Expr> it, std::unique_ptr<BlockStmt> b)
    : var(std::move(v)), iterable(std::move(it)), body(std::move(b)) {}
FunctionStmt::FunctionStmt(std::string n, std::vector<std::string> p, std::unique_ptr<BlockStmt> b)
    : name(std::move(n)), params(std::move(p)), body(std::move(b)) {}
Function::Function(std::vector<std::string> p, const BlockStmt *b)
    : params(std::move(p)), body(b) {}

// ────────────────────── Lexer ───────────────────────────
Lexer::Lexer(std::string s) : source_(std::move(s)) {}

bool Lexer::atEnd() const { return current_ >= source_.size(); }
char Lexer::adv() { return source_[current_++]; }
char Lexer::peek() const { return atEnd() ? '\0' : source_[current_]; }
char Lexer::peek2() const { return current_ + 1 >= source_.size() ? '\0' : source_[current_ + 1]; }
void Lexer::add(TokenType t) { tokens_.push_back({t, source_.substr(start_, current_ - start_), line_}); }

void Lexer::skipWS()
{
    for (;;)
    {
        char c = peek();
        if (c == ' ' || c == '\r' || c == '\t')
        {
            adv();
        }
        else if (c == '/' && peek2() == '/')
        {
            while (peek() != '\n' && !atEnd())
                adv();
        }
        else
            break;
    }
}

void Lexer::string()
{
    while (peek() != '"' && !atEnd())
    {
        if (peek() == '\n')
            line_++;
        if (peek() == '\\')
            adv();
        adv();
    }
    if (atEnd())
        return;
    adv(); // closing "
    std::string raw = source_.substr(start_ + 1, current_ - start_ - 2);
    tokens_.push_back({TokenType::STRING, raw, line_});
}

void Lexer::number()
{
    while (isdigit(peek()))
        adv();
    if (peek() == '.' && isdigit(peek2()))
    {
        adv();
        while (isdigit(peek()))
            adv();
    }
    add(TokenType::NUMBER);
}

void Lexer::identifier()
{
    while (isalnum(peek()) || peek() == '_')
        adv();
    std::string txt = source_.substr(start_, current_ - start_);
    add(kw(txt));
}

TokenType Lexer::kw(const std::string &s) const
{
    static const std::unordered_map<std::string, TokenType> m = {
        {"if", TokenType::IF}, {"else", TokenType::ELSE}, {"then", TokenType::THEN}, {"while", TokenType::WHILE}, {"for", TokenType::FOR}, {"in", TokenType::IN}, {"break", TokenType::BREAK}, {"continue", TokenType::CONTINUE}, {"end", TokenType::END}, {"function", TokenType::FUNCTION}, {"return", TokenType::RETURN}, {"true", TokenType::TRUE}, {"false", TokenType::FALSE}, {"nil", TokenType::NIL}, {"and", TokenType::AND}, {"or", TokenType::OR}, {"not", TokenType::NOT}};
    auto it = m.find(s);
    return it == m.end() ? TokenType::IDENTIFIER : it->second;
}

void Lexer::scan()
{
    skipWS();
    if (atEnd())
        return;
    start_ = current_;
    char c = adv();
    switch (c)
    {
    case '(':
        add(TokenType::LEFT_PAREN);
        break;
    case ')':
        add(TokenType::RIGHT_PAREN);
        break;
    case '{':
        add(TokenType::LEFT_BRACE);
        break;
    case '}':
        add(TokenType::RIGHT_BRACE);
        break;
    case '[':
        add(TokenType::LEFT_BRACKET);
        break;
    case ']':
        add(TokenType::RIGHT_BRACKET);
        break;
    case ',':
        add(TokenType::COMMA);
        break;
    case '.':
        add(TokenType::DOT);
        break;
    case ';':
        add(TokenType::SEMICOLON);
        break;
    case '+':
        add(peek() == '=' ? (adv(), TokenType::PLUS_EQUAL) : TokenType::PLUS);
        break;
    case '-':
        add(peek() == '=' ? (adv(), TokenType::MINUS_EQUAL) : TokenType::MINUS);
        break;
    case '*':
        add(peek() == '=' ? (adv(), TokenType::STAR_EQUAL) : TokenType::STAR);
        break;
    case '/':
        add(peek() == '=' ? (adv(), TokenType::SLASH_EQUAL) : TokenType::SLASH);
        break;
    case '%':
        add(peek() == '=' ? (adv(), TokenType::PERCENT_EQUAL) : TokenType::PERCENT);
        break;
    case '^':
        add(peek() == '=' ? (adv(), TokenType::CARET_EQUAL) : TokenType::CARET);
        break;
    case '!':
        add(peek() == '=' ? (adv(), TokenType::BANG_EQUAL) : TokenType::BANG);
        break;
    case '=':
        add(peek() == '=' ? (adv(), TokenType::EQUAL_EQUAL) : TokenType::EQUAL);
        break;
    case '<':
        add(peek() == '=' ? (adv(), TokenType::LESS_EQUAL) : TokenType::LESS);
        break;
    case '>':
        add(peek() == '=' ? (adv(), TokenType::GREATER_EQUAL) : TokenType::GREATER);
        break;
    case '"':
        string();
        break;
    case '\n':
        add(TokenType::NEWLINE);
        line_++;
        break;
    default:
        if (isdigit(c))
            number();
        else if (isalpha(c) || c == '_')
            identifier();
    }
}

std::vector<Token> Lexer::tokenize()
{
    while (!atEnd())
        scan();
    tokens_.push_back({TokenType::END_OF_FILE, "", line_});
    return tokens_;
}

// ────────────────────── Parser ───────────────────────────
Parser::Parser(const std::vector<Token> &t) : tk(t), idx(0) {}
const Token &Parser::peek() const { return tk[idx]; }
const Token &Parser::prev() const { return tk[idx - 1]; }
bool Parser::atEnd() const { return peek().type == TokenType::END_OF_FILE; }
bool Parser::check(TokenType t) const { return peek().type == t; }
bool Parser::match(TokenType t)
{
    if (check(t))
    {
        ++idx;
        return true;
    }
    return false;
}
Token Parser::need(TokenType t, const char *msg)
{
    if (check(t))
        return tk[idx++];
    throw std::runtime_error(msg);
}
Token Parser::adv()
{
    if (!check(TokenType::END_OF_FILE))
        idx++;
    return tk[idx - 1];
}

// ────────────────────── Parser — верхний уровень ─────
std::vector<std::unique_ptr<Stmt>> Parser::parse()
{
    std::vector<std::unique_ptr<Stmt>> prog;
    while (!atEnd())
        if (auto s = decl())
            prog.push_back(std::move(s));
    return prog;
}
std::unique_ptr<Stmt> Parser::decl()
{
    while (match(TokenType::NEWLINE))
    {
    }
    if (atEnd())
        return nullptr;
    if (match(TokenType::FUNCTION))
        return funcDecl();
    return stmt();
}
std::unique_ptr<Stmt> Parser::stmt()
{
    while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON))
    {
    }

    if (match(TokenType::IF))
    {
        return ifStmt();
    }
    if (match(TokenType::WHILE))
    {
        return whileStmt();
    }
    if (match(TokenType::FOR))
    {
        return forStmt();
    }
    if (match(TokenType::RETURN))
    {
        return returnStmt();
    }
    if (match(TokenType::BREAK))
    {
        return std::make_unique<BreakStmt>();
    }
    if (match(TokenType::CONTINUE))
    {
        return std::make_unique<ContinueStmt>();
    }

    return exprStmt();
}
std::unique_ptr<BlockStmt> Parser::block()
{
    std::vector<std::unique_ptr<Stmt>> ss;
    for (;;)
    {
        // 1) Сначала «съедаем» любой перевод строки или ';'
        while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON))
        {
            /* ничего не делаем, просто пропускаем */
        }

        // 2) Теперь, если мы на END или ELSE (или EOF), выходим из цикла:
        if (check(TokenType::END) || check(TokenType::ELSE) || atEnd())
            break;

        // 3) Иначе, парсим очередное объявление/оператор:
        if (auto s = decl())
        {
            ss.push_back(std::move(s));
        }
    }

    // После того как вышли из цикла, если это действительно END, съедаем его:
    if (check(TokenType::END))
    {
        need(TokenType::END, "expect 'end'");
    }

    return std::make_unique<BlockStmt>(std::move(ss));
}

// ── Parser::ifStmt()
std::unique_ptr<Stmt> Parser::ifStmt()
{
    // Сначала облицовываем базовый if: условие уже прочитано
    auto cond = expr();
    // Проглотить THEN или NEWLINE (если они есть)
    match(TokenType::THEN) || match(TokenType::NEWLINE);

    // Парсим «then»-блок (он может быть многострочным или однострочным)
    std::unique_ptr<BlockStmt> thenB;
    if (match(TokenType::NEWLINE))
    {
        // многострочный вариант: блок до «end» или «else»
        thenB = block();
    }
    else
    {
        std::vector<std::unique_ptr<Stmt>> stmts;
        stmts.push_back(stmt());
        thenB = std::make_unique<BlockStmt>(std::move(stmts));
    }

    auto rootIf = std::make_unique<IfStmt>(std::move(cond), std::move(thenB), nullptr);

    IfStmt *current = rootIf.get();

    while (match(TokenType::ELSE))
    {
        if (match(TokenType::IF))
        {
            auto eCond = expr();
            match(TokenType::THEN) || match(TokenType::NEWLINE);

            std::unique_ptr<BlockStmt> eThen;
            if (match(TokenType::NEWLINE))
            {
                eThen = block();
            }
            else
            {
                std::vector<std::unique_ptr<Stmt>> tmp;
                tmp.push_back(stmt());
                eThen = std::make_unique<BlockStmt>(std::move(tmp));
            }

            auto nestedIf = std::make_unique<IfStmt>(std::move(eCond), std::move(eThen), nullptr);
            std::vector<std::unique_ptr<Stmt>> wrap;
            wrap.push_back(std::move(nestedIf));
            current->elseB = std::make_unique<BlockStmt>(std::move(wrap));
            current = static_cast<IfStmt *>(current->elseB->stmts[0].get());
        }
        else
        {
            auto elseBlock = block();
            current->elseB = std::move(elseBlock);
            break;
        }
    }
    if (check(TokenType::IF))
    {
        adv();
    }

    return rootIf;
}

std::unique_ptr<Stmt> Parser::whileStmt()
{
    auto c = expr();
    auto b = block();
    if (check(TokenType::WHILE))
        adv();
    return std::make_unique<WhileStmt>(std::move(c), std::move(b));
}
std::unique_ptr<Stmt> Parser::forStmt()
{
    auto v = need(TokenType::IDENTIFIER, "loop var").lexeme;
    need(TokenType::IN, "in");
    auto it = expr();
    auto b = block();
    if (check(TokenType::FOR))
        adv();
    return std::make_unique<ForStmt>(v, std::move(it), std::move(b));
}
std::unique_ptr<Stmt> Parser::returnStmt()
{
    std::unique_ptr<Expr> v;
    if (!check(TokenType::NEWLINE) && !check(TokenType::SEMICOLON))
        v = expr();
    match(TokenType::SEMICOLON) || match(TokenType::NEWLINE);
    return std::make_unique<ReturnStmt>(std::move(v));
}
std::unique_ptr<Stmt> Parser::exprStmt()
{
    auto e = expr();
    match(TokenType::SEMICOLON) || match(TokenType::NEWLINE);
    return std::make_unique<ExprStmt>(std::move(e));
}
std::unique_ptr<Stmt> Parser::funcDecl()
{
    auto name = need(TokenType::IDENTIFIER, "name").lexeme;
    need(TokenType::LEFT_PAREN, "(");
    std::vector<std::string> ps;
    if (!check(TokenType::RIGHT_PAREN))
    {
        do
            ps.push_back(need(TokenType::IDENTIFIER, "param").lexeme);
        while (match(TokenType::COMMA));
    }
    need(TokenType::RIGHT_PAREN, ")");
    auto b = block();
    if (check(TokenType::FUNCTION))
        adv();
    return std::make_unique<FunctionStmt>(name, std::move(ps), std::move(b));
}

// ────────────────────── Pratt-выражения ───────────────
std::unique_ptr<Expr> Parser::expr() { return assign(); }
// ─────────────────── Parser::assign() ───────────────────
// (оставляем ваш код пропуска пустых строк/точек‐с‐запятой)
std::unique_ptr<Expr> Parser::assign()
{
    while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON))
    {
    }

    auto left = lor();
    if (match(TokenType::EQUAL) || match(TokenType::PLUS_EQUAL) ||
        match(TokenType::MINUS_EQUAL) || match(TokenType::STAR_EQUAL) ||
        match(TokenType::SLASH_EQUAL) || match(TokenType::PERCENT_EQUAL) ||
        match(TokenType::CARET_EQUAL))
    {
        TokenType op = prev().type;
        while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON))
        {
        }
        auto right = assign();
        return std::make_unique<BinaryExpr>(std::move(left), op, std::move(right));
    }
    return left;
}

// ─────────────────── Parser::lor() ───────────────────
std::unique_ptr<Expr> Parser::lor()
{
    while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON))
    {
    }
    auto expr_node = land();
    while (match(TokenType::OR))
    {
        TokenType op = prev().type;
        while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON))
        {
        }
        auto right = land();
        expr_node = std::make_unique<BinaryExpr>(std::move(expr_node), op, std::move(right));
    }
    return expr_node;
}

// ─────────────────── Parser::land() ───────────────────
std::unique_ptr<Expr> Parser::land()
{
    while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON))
    {
    }
    auto expr_node = equality();
    while (match(TokenType::AND))
    {
        TokenType op = prev().type;
        while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON))
        {
        }
        auto right = equality();
        expr_node = std::make_unique<BinaryExpr>(std::move(expr_node), op, std::move(right));
    }
    return expr_node;
}

// ───────────────── Parser::equality() ─────────────────
std::unique_ptr<Expr> Parser::equality()
{
    while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON))
    {
    }
    auto expr_node = compare();
    while (match(TokenType::EQUAL_EQUAL) || match(TokenType::BANG_EQUAL))
    {
        TokenType op = prev().type;
        while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON))
        {
        }
        auto right = compare();
        expr_node = std::make_unique<BinaryExpr>(std::move(expr_node), op, std::move(right));
    }
    return expr_node;
}

// ────────────────── Parser::compare() ──────────────────
std::unique_ptr<Expr> Parser::compare()
{
    while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON))
    {
    }
    auto expr_node = term();
    while (match(TokenType::LESS) || match(TokenType::LESS_EQUAL) ||
           match(TokenType::GREATER) || match(TokenType::GREATER_EQUAL))
    {
        TokenType op = prev().type;
        while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON))
        {
        }
        auto right = term();
        expr_node = std::make_unique<BinaryExpr>(std::move(expr_node), op, std::move(right));
    }
    return expr_node;
}

// ─────────────────── Parser::term() ───────────────────
std::unique_ptr<Expr> Parser::term()
{
    while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON))
    {
    }
    auto expr_node = factor();
    while (match(TokenType::PLUS) || match(TokenType::MINUS))
    {
        TokenType op = prev().type;
        while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON))
        {
        }
        auto right = factor();
        expr_node = std::make_unique<BinaryExpr>(std::move(expr_node), op, std::move(right));
    }
    return expr_node;
}

// ────────────────── Parser::factor() ──────────────────
std::unique_ptr<Expr> Parser::factor()
{
    while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON))
    {
    }
    auto expr_node = power();
    while (match(TokenType::STAR) || match(TokenType::SLASH) || match(TokenType::PERCENT))
    {
        TokenType op = prev().type;
        while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON))
        {
        }
        auto right = power();
        expr_node = std::make_unique<BinaryExpr>(std::move(expr_node), op, std::move(right));
    }
    return expr_node;
}

// ────────────────── Parser::power() ──────────────────
std::unique_ptr<Expr> Parser::power()
{
    auto expr_node = unary();
    while (match(TokenType::CARET))
    {
        TokenType op = prev().type;
        auto right = unary();
        expr_node = std::make_unique<BinaryExpr>(std::move(expr_node), op, std::move(right));
    }
    return expr_node;
}

std::unique_ptr<Expr> Parser::unary() {
    if ( match(TokenType::NOT)    // логика «не»
      || match(TokenType::BANG)   // логика «!»
      || match(TokenType::MINUS)  // унарный минус
    ) {
        // СРАЗУ берём prev().type — это ДОЛЖЕН быть именно MINUS (10), а не NUMBER
        TokenType op = prev().type;
        // Дальше рекурсивно распарсим правую часть, т.е. число 3.2
        auto rightExpr = unary();
        return std::make_unique<UnaryExpr>(op, std::move(rightExpr));
    }
    // Если никакого унарного нет — сразу уходим на primary()
    return primary();
}

// ────────────────────── primary + вызовы ─────────────
std::unique_ptr<Expr> Parser::primary()
{
    // Пропускаем пустые переводы строк и точку с запятой,
    // чтобы парсер не ломался на них внутри выражений.
    while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON))
    {
    }

    // Литеральные значения: число, строка, true, false, nil
    if (match(TokenType::NUMBER))
        return std::make_unique<LiteralExpr>(std::stod(prev().lexeme));
    if (match(TokenType::STRING))
        return std::make_unique<LiteralExpr>(prev().lexeme);
    if (match(TokenType::TRUE))
        return std::make_unique<LiteralExpr>(true);
    if (match(TokenType::FALSE))
        return std::make_unique<LiteralExpr>(false);
    if (match(TokenType::NIL))
        return std::make_unique<LiteralExpr>();

    // Идентификаторы (переменные) и возможные за ними вызовы или индексация
    if (match(TokenType::IDENTIFIER))
    {
        std::unique_ptr<Expr> base = std::make_unique<VariableExpr>(prev().lexeme);
        for (;;)
        {
            if (match(TokenType::LEFT_PAREN))
            {
                base = finishCall(std::move(base)); // func(...)
            }
            else if (match(TokenType::LEFT_BRACKET))
            {
                auto idx = expr(); // var[expr]
                need(TokenType::RIGHT_BRACKET, "]");
                base = std::make_unique<IndexExpr>(std::move(base), std::move(idx));
            }
            else
            {
                break;
            }
        }
        return base;
    }

    // Литерал-список: [ elem1, elem2, ... , ]  (последняя запятая разрешена)
    if (match(TokenType::LEFT_BRACKET))
    {
        std::vector<std::unique_ptr<Expr>> els;
        if (!check(TokenType::RIGHT_BRACKET))
        {
            // Парсим первый элемент списка
            els.push_back(expr());

            // Парсим остальные: после каждого запятого пропускаем NEWLINE/SEMICOLON
            while (match(TokenType::COMMA))
            {
                while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON))
                {
                    // просто пропускаем пустые строки/`;`
                }
                // Если сразу ’]’ — это trailing comma, выходим из цикла
                if (check(TokenType::RIGHT_BRACKET))
                    break;
                // Иначе парсим следующий элемент
                els.push_back(expr());
            }
        }
        need(TokenType::RIGHT_BRACKET, "]");
        return std::make_unique<ListExpr>(std::move(els));
    }

    // Скобочное выражение: (expr)
    if (match(TokenType::LEFT_PAREN))
    {
        auto e = expr();
        need(TokenType::RIGHT_PAREN, ")");
        return e;
    }

    // Анонимная функция: function(params) body end function
    if (match(TokenType::FUNCTION))
    {
        need(TokenType::LEFT_PAREN, "(");
        std::vector<std::string> ps;
        if (!check(TokenType::RIGHT_PAREN))
        {
            do
            {
                ps.push_back(need(TokenType::IDENTIFIER, "param").lexeme);
            } while (match(TokenType::COMMA));
        }
        need(TokenType::RIGHT_PAREN, ")");
        auto body = block();
        need(TokenType::FUNCTION, "function");
        return std::make_unique<FunctionExpr>(std::move(ps), std::move(body));
    }

    // Если ни одно из вышеперечисленных — бросаем ошибку
    throw std::runtime_error("unexpected token");
}

std::unique_ptr<Expr> Parser::finishCall(std::unique_ptr<Expr> callee)
{
    std::vector<std::unique_ptr<Expr>> args;
    if (!check(TokenType::RIGHT_PAREN))
    {
        do
            args.push_back(expr());
        while (match(TokenType::COMMA));
    }
    need(TokenType::RIGHT_PAREN, ")");
    return std::make_unique<CallExpr>(std::move(callee), std::move(args));
}

// ────────────────────── Runtime helpers ───────────────
static std::istream *g_in = nullptr;
static std::ostream *g_out = nullptr;
static std::unordered_map<std::string, Value> globals;
using Builtin = std::function<Value(const std::vector<Value> &)>;
static std::unordered_map<std::string, Builtin> builtins;

static void printVal(const Value &v)
{
    if (std::holds_alternative<std::monostate>(v))
    {
        *g_out << "nil";
    }
    else if (std::holds_alternative<double>(v))
    {
        double d = std::get<double>(v);
        if (std::trunc(d) == d)
            *g_out << static_cast<long long>(d);
        else
            *g_out << d;
    }
    else if (std::holds_alternative<std::string>(v))
    {
        const auto &s = std::get<std::string>(v);
        if (s.find(' ') != std::string::npos)
            *g_out << '"' << s << '"';
        else
            *g_out << s;
    }
    else
    {
        *g_out << "<list|fn>";
    }
}

static void regBuiltins()
{
    if (!builtins.empty())
        return;

    // 1) print, println, read, lower, upper, split, join, replace остаются без изменений
    builtins["print"] = [](const std::vector<Value> &a) -> Value
    {
        // Если вызвали print() без аргументов — просто возвращаемся
        if (a.empty())
            return Value(0.0);

        // Печатаем первый аргумент
        printVal(a[0]);

        // Для всех последующих допечатываем через пробел (или без, как тебе нужно)
        for (size_t i = 1; i < a.size(); ++i)
        {
            *g_out << " "; // или другой разделитель, если нужно
            printVal(a[i]);
        }

        return Value(0.0);
    };
    builtins["println"] = [](const std::vector<Value> &a) -> Value
    {
        if (!a.empty())
            printVal(a[0]);
        *g_out << "\n";
        return Value();
    };
    builtins["read"] = [](const std::vector<Value> &) -> Value
    {
        std::string line;
        std::getline(*g_in, line);
        return Value(line);
    };
    builtins["lower"] = [](const std::vector<Value> &a) -> Value
    {
        std::string s = std::get<std::string>(a[0]);
        std::transform(s.begin(), s.end(), s.begin(),
                       [](unsigned char c)
                       { return std::tolower(c); });
        return Value(s);
    };
    builtins["upper"] = [](const std::vector<Value> &a) -> Value
    {
        std::string s = std::get<std::string>(a[0]);
        std::transform(s.begin(), s.end(), s.begin(),
                       [](unsigned char c)
                       { return std::toupper(c); });
        return Value(s);
    };
    builtins["split"] = [](const std::vector<Value> &a) -> Value
    {
        std::string s = std::get<std::string>(a[0]);
        std::string delim = a.size() > 1 ? std::get<std::string>(a[1]) : " ";
        RawList outRaw;
        size_t pos = 0, p;
        while ((p = s.find(delim, pos)) != std::string::npos)
        {
            outRaw.push_back(std::make_shared<Value>(s.substr(pos, p - pos)));
            pos = p + delim.size();
        }
        outRaw.push_back(std::make_shared<Value>(s.substr(pos)));
        auto outPtr = std::make_shared<RawList>(std::move(outRaw));
        return Value(outPtr);
    };
    builtins["join"] = [](const std::vector<Value> &a) -> Value
    {
        const auto &listPtr = std::get<List>(a[0]); // shared_ptr<RawList>
        std::string delim = a.size() > 1 ? std::get<std::string>(a[1]) : "";
        std::ostringstream ss;
        for (size_t i = 0; i < listPtr->size(); ++i)
        {
            const Value &el = *(*listPtr)[i];
            ss << std::get<std::string>(el);
            if (i + 1 != listPtr->size())
                ss << delim;
        }
        return Value(ss.str());
    };
    builtins["replace"] = [](const std::vector<Value> &a) -> Value
    {
        std::string s = std::get<std::string>(a[0]);
        std::string oldr = std::get<std::string>(a[1]);
        std::string neu = std::get<std::string>(a[2]);
        size_t pos = 0;
        while ((pos = s.find(oldr, pos)) != std::string::npos)
        {
            s.replace(pos, oldr.size(), neu);
            pos += neu.size();
        }
        return Value(s);
    };

    // 2) len — теперь проверяем, либо строку, либо List
    builtins["len"] = [](const std::vector<Value> &a) -> Value
    {
        if (std::holds_alternative<std::string>(a[0]))
        {
            return Value(static_cast<double>(std::get<std::string>(a[0]).size()));
        }
        else if (std::holds_alternative<List>(a[0]))
        {
            auto listPtr = std::get<List>(a[0]); // shared_ptr<RawList>
            return Value(static_cast<double>(listPtr->size()));
        }
        else
        {
            throw RuntimeError{"len: unsupported type"};
        }
    };

    // 3) range — возвращаем shared_ptr<RawList>
    builtins["range"] = [](const std::vector<Value> &a) -> Value
    {
        double start = std::get<double>(a[0]);
        double stop = std::get<double>(a[1]);
        double step = a.size() > 2 ? std::get<double>(a[2]) : 1.0;
        auto raw = std::make_shared<RawList>();
        if (step != 0.0)
        {
            if (step > 0)
            {
                for (double v = start; v < stop; v += step)
                {
                    raw->push_back(std::make_shared<Value>(v));
                }
            }
            else
            {
                for (double v = start; v > stop; v += step)
                {
                    raw->push_back(std::make_shared<Value>(v));
                }
            }
        }
        return Value(raw);
    };

    // 4) push — модифицируем «по ссылке»
    builtins["push"] = [](const std::vector<Value> &a) -> Value
    {
        if (!std::holds_alternative<List>(a[0]))
        {
            throw RuntimeError{"push: first argument is not a list"};
        }
        auto listPtr = std::get<List>(a[0]); // shared_ptr<RawList>
        listPtr->push_back(std::make_shared<Value>(a[1]));
        return Value(listPtr);
    };

    // 5) pop — удаляем последний элемент
    builtins["pop"] = [](const std::vector<Value> &a) -> Value
    {
        if (!std::holds_alternative<List>(a[0]))
        {
            throw RuntimeError{"pop: first argument is not a list"};
        }
        auto listPtr = std::get<List>(a[0]);
        if (listPtr->empty())
        {
            throw RuntimeError{"pop: cannot pop from empty list"};
        }
        // Берём значение последнего элемента
        Value result = *listPtr->back();
        listPtr->pop_back();
        return result;
    };

    // 6) insert — вставляем в указанную позицию
    builtins["insert"] = [](const std::vector<Value> &a) -> Value
    {
        if (!std::holds_alternative<List>(a[0]) || !std::holds_alternative<double>(a[1]))
        {
            throw RuntimeError{"insert: bad arguments"};
        }
        auto listPtr = std::get<List>(a[0]);
        size_t idx = static_cast<size_t>(std::get<double>(a[1]));
        if (idx > listPtr->size())
        {
            throw RuntimeError{"insert: index out of range"};
        }
        listPtr->insert(listPtr->begin() + idx,
                        std::make_shared<Value>(a[2]));
        return Value(listPtr);
    };

    // 7) remove — удаляем по индексу и возвращаем старое значение
    builtins["remove"] = [](const std::vector<Value> &a) -> Value
    {
        if (!std::holds_alternative<List>(a[0]) || !std::holds_alternative<double>(a[1]))
        {
            throw RuntimeError{"remove: bad arguments"};
        }
        auto listPtr = std::get<List>(a[0]);
        size_t idx = static_cast<size_t>(std::get<double>(a[1]));
        if (idx >= listPtr->size())
        {
            throw RuntimeError{"remove: index out of range"};
        }
        Value removed = *(*listPtr)[idx];
        listPtr->erase(listPtr->begin() + idx);
        return removed;
    };

    // 8) sort — сортируем «на месте»; кидаем, если смешанные типы
    builtins["sort"] = [](const std::vector<Value> &a) -> Value
    {
        if (!std::holds_alternative<List>(a[0]))
        {
            throw RuntimeError{"sort: first argument is not a list"};
        }
        auto listPtr = std::get<List>(a[0]);
        // Проверяем, все ли числа или все ли строки
        bool all_num = std::all_of(listPtr->begin(), listPtr->end(),
                                   [](auto &p)
                                   { return std::holds_alternative<double>(*p); });
        bool all_str = std::all_of(listPtr->begin(), listPtr->end(),
                                   [](auto &p)
                                   { return std::holds_alternative<std::string>(*p); });
        if (!all_num && !all_str)
        {
            throw RuntimeError{"sort: list contains mixed or unsupported types"};
        }
        // Сортируем
        std::sort(
            listPtr->begin(),
            listPtr->end(),
            [all_num](auto &l, auto &r)
            {
                if (all_num)
                    return std::get<double>(*l) < std::get<double>(*r);
                else
                    return std::get<std::string>(*l) < std::get<std::string>(*r);
            });
        return Value(listPtr);
    };

    // 9) stacktrace (если нужно, можно оставить пустую реализацию)
    builtins["stacktrace"] = [](const std::vector<Value> &) -> Value
    {
        return Value(std::make_shared<RawList>()); // пустой список
    };

    builtins["abs"] = [](const std::vector<Value> &a) -> Value
    {
        if (a.size() != 1 || !std::holds_alternative<double>(a[0]))
            throw RuntimeError{"abs: expected one numeric argument"};
        return Value(std::fabs(std::get<double>(a[0])));
    };

    builtins["ceil"] = [](const std::vector<Value> &a) -> Value
    {
        if (a.size() != 1 || !std::holds_alternative<double>(a[0]))
            throw RuntimeError{"ceil: expected one numeric argument"};
        return Value(std::ceil(std::get<double>(a[0])));
    };

    builtins["floor"] = [](const std::vector<Value> &a) -> Value
    {
        if (a.size() != 1 || !std::holds_alternative<double>(a[0]))
            throw RuntimeError{"floor: expected one numeric argument"};
        return Value(std::floor(std::get<double>(a[0])));
    };

    builtins["round"] = [](const std::vector<Value> &a) -> Value
    {
        if (a.size() != 1 || !std::holds_alternative<double>(a[0]))
            throw RuntimeError{"round: expected one numeric argument"};
        return Value(std::floor(std::get<double>(a[0]) + 0.5));
    };

    builtins["sqrt"] = [](const std::vector<Value> &a) -> Value
    {
        if (a.size() != 1 || !std::holds_alternative<double>(a[0]))
            throw RuntimeError{"sqrt: expected one numeric argument"};
        double v = std::get<double>(a[0]);
        if (v < 0.0)
            throw RuntimeError{"sqrt: negative argument"};
        return Value(std::sqrt(v));
    };

    builtins["rnd"] = [](const std::vector<Value> &a) -> Value
    {
        if (a.size() != 1 || !std::holds_alternative<double>(a[0]))
            throw RuntimeError{"rnd: expected one numeric argument"};
        int n = static_cast<int>(std::get<double>(a[0]));
        if (n <= 0)
            return Value(0.0);
        return Value(static_cast<double>(std::rand() % n));
    };

    builtins["parse_num"] = [](const std::vector<Value> &a) -> Value
    {
        if (a.size() != 1 || !std::holds_alternative<std::string>(a[0]))
            throw RuntimeError{"parse_num: expected one string argument"};
        const std::string &s = std::get<std::string>(a[0]);
        char *endptr = nullptr;
        double x = std::strtod(s.c_str(), &endptr);
        if (endptr == s.c_str() || *endptr != '\0')
            return Value(); // nil
        return Value(x);
    };

    builtins["to_string"] = [](const std::vector<Value> &a) -> Value
    {
        if (a.size() != 1 || !std::holds_alternative<double>(a[0]))
            throw RuntimeError{"to_string: expected one numeric argument"};
        return Value(std::to_string(std::get<double>(a[0])));
    };

    for (auto &it : builtins)
    {
        std::cerr << "BUILTIN: " << it.first << "\n";
    }
}

// fwd-decls
static Value eval(const Expr *e);
static void exec(const Stmt *s);
static void execBlock(const BlockStmt *b)
{
    for (auto &st : b->stmts)
        exec(st.get());
}

static double truthy(const Value &v)
{
    if (std::holds_alternative<std::monostate>(v))
    {
        return 0.0;
    }
    if (std::holds_alternative<double>(v))
    {
        return std::get<double>(v) != 0.0 ? 1.0 : 0.0;
    }
    if (std::holds_alternative<std::string>(v))
    {
        return !std::get<std::string>(v).empty() ? 1.0 : 0.0;
    }
    if (std::holds_alternative<List>(v))
    {
        // Теперь List — это shared_ptr<RawList>, поэтому проверяем через ->
        auto listPtr = std::get<List>(v);
        return (!listPtr->empty()) ? 1.0 : 0.0;
    }
    return 1.0;
}

// ────────────────────── eval(expr) — main ─────────────
static Value eval(const Expr *e)
{
    if (dynamic_cast<const VariableExpr *>(e)) {
        std::cerr << "[DBG] eval: VariableExpr\n";
    } else if (dynamic_cast<const LiteralExpr *>(e)) {
        std::cerr << "[DBG] eval: LiteralExpr\n";
    } else if (dynamic_cast<const ListExpr *>(e)) {
        std::cerr << "[DBG] eval: ListExpr\n";
    } else if (dynamic_cast<const IndexExpr *>(e)) {
        std::cerr << "[DBG] eval: IndexExpr\n";
    } else if (dynamic_cast<const UnaryExpr *>(e)) {
        std::cerr << "[DBG] eval: UnaryExpr\n";
    } else if (dynamic_cast<const BinaryExpr *>(e)) {
        std::cerr << "[DBG] eval: BinaryExpr\n";
    } else if (dynamic_cast<const FunctionExpr *>(e)) {
        std::cerr << "[DBG] eval: FunctionExpr\n";
    } else if (dynamic_cast<const CallExpr *>(e)) {
        std::cerr << "[DBG] eval: CallExpr\n";
    } else {
        std::cerr << "[DBG] eval: UNKNOWN_EXPR\n";
    }
    // variables
    if (auto v = dynamic_cast<const VariableExpr *>(e))
    {
        auto it = globals.find(v->name);
        if (it == globals.end())
            return Value(); // nil
        return it->second;
    }
    // literals
    if (auto v = dynamic_cast<const LiteralExpr *>(e))
    {
        switch (v->kind)
        {
        case LiteralExpr::Kind::NIL:
            return Value();
        case LiteralExpr::Kind::NUM:
            return Value(v->num);
        case LiteralExpr::Kind::BOOL:
            return Value(v->boolean ? 1.0 : 0.0);
        case LiteralExpr::Kind::STR:
            return Value(v->str);
        }
    }
    // list
    if (auto v = dynamic_cast<const ListExpr *>(e))
    {
        // Создаём shared_ptr на реальный вектор
        auto raw = std::make_shared<RawList>();

        // Заполняем каждый элемент: eval(el) даёт Value, оборачиваем в shared_ptr<Value>
        for (auto &el : v->elems)
        {
            Value elemValue = eval(el.get());
            raw->push_back(std::make_shared<Value>(std::move(elemValue)));
        }

        // Возвращаем Value, внутри которого List = shared_ptr<RawList>
        return Value(raw);
    }
    // index
    if (auto v = dynamic_cast<const IndexExpr *>(e))
    {
        // Сначала вычисляем «контейнер» и «индекс»
        Value objV = eval(v->obj.get());
        Value idxV = eval(v->idx.get());

        // Проверяем, что objV — именно List (shared_ptr<RawList>), а idxV — число
        if (!std::holds_alternative<List>(objV) || !std::holds_alternative<double>(idxV))
        {
            throw RuntimeError{"Indexing: first argument is not a list or second is not a number."};
        }

        // Берём сам shared_ptr<RawList>
        auto listPtr = std::get<List>(objV);
        size_t i = static_cast<size_t>(std::get<double>(idxV));

        // Проверяем выход за границы
        if (i >= listPtr->size())
        {
            throw RuntimeError{"Indexing: index out of bounds."};
        }

        // Возвращаем копию Value, на который указывает listPtr->at(i)
        return *(*listPtr)[i];
    }
    // unary
    if (auto v = dynamic_cast<const UnaryExpr *>(e))
    {
         std::cerr << "[DBG] eval: got UnaryExpr with op = " << static_cast<int>(v->op) << "\n";
        Value r = eval(v->right.get());
        double d = std::holds_alternative<double>(r) ? std::get<double>(r) : 0.0;
        switch (v->op)
        {
        case TokenType::MINUS:
            return Value(-d);
        case TokenType::BANG:
        case TokenType::NOT:
            return Value(truthy(r) ? 0.0 : 1.0);
        default:
            throw RuntimeError{"G"};
        }
    }
    // assignments (+ compound)
    if (auto b = dynamic_cast<const BinaryExpr *>(e))
    {
        switch (b->op)
        {
        case TokenType::EQUAL: // простое присваивание
        case TokenType::PLUS_EQUAL:
        case TokenType::MINUS_EQUAL:
        case TokenType::STAR_EQUAL:
        case TokenType::SLASH_EQUAL:
        case TokenType::PERCENT_EQUAL:
        case TokenType::CARET_EQUAL:
        {
            auto var = dynamic_cast<const VariableExpr *>(b->left.get());
            if (!var)
                throw RuntimeError{"H"};
            std::string name = var->name;
            Value rhs = eval(b->right.get());

            if (b->op == TokenType::EQUAL)
            { // обычное =
                globals[name] = rhs;
                return rhs;
            }

            auto it = globals.find(name); // compound-assign: переменная обязана существовать
            if (it == globals.end())
                throw RuntimeError{"I"};
            if (!std::holds_alternative<double>(rhs) ||
                !std::holds_alternative<double>(it->second))
                throw RuntimeError{"J"};

            double lhs = std::get<double>(it->second),
                   rd = std::get<double>(rhs),
                   res = lhs;
            switch (b->op)
            {
            case TokenType::PLUS_EQUAL:
                res = lhs + rd;
                break;
            case TokenType::MINUS_EQUAL:
                res = lhs - rd;
                break;
            case TokenType::STAR_EQUAL:
                res = lhs * rd;
                break;
            case TokenType::SLASH_EQUAL:
                res = lhs / rd;
                break;
            case TokenType::PERCENT_EQUAL:
                res = std::fmod(lhs, rd);
                break;
            case TokenType::CARET_EQUAL:
                res = std::pow(lhs, rd);
                break;
            default:;
            }
            it->second = Value(res);
            return Value(res);
        }
        default:
            break;
        }
        // остальные бинарные
        auto needNum = [](const Value &v) -> double
        {
            if (!std::holds_alternative<double>(v))
                throw RuntimeError{"K"};
            return std::get<double>(v);
        };
        Value lhs = eval(b->left.get()), rhs = eval(b->right.get());
        switch (b->op)
        {
        case TokenType::PLUS:
            if (std::holds_alternative<double>(lhs) && std::holds_alternative<double>(rhs))
                return Value(std::get<double>(lhs) + std::get<double>(rhs));
            if (std::holds_alternative<std::string>(lhs) && std::holds_alternative<std::string>(rhs))
                return Value(std::get<std::string>(lhs) + std::get<std::string>(rhs));
            throw RuntimeError{"PLUS: incompatible types"};

        case TokenType::STAR:
            /* num * num */
            if (std::holds_alternative<double>(lhs) && std::holds_alternative<double>(rhs))
                return Value(std::get<double>(lhs) * std::get<double>(rhs));
            /* str * num */
            if (std::holds_alternative<std::string>(lhs) && std::holds_alternative<double>(rhs))
            {
                int n = static_cast<int>(std::get<double>(rhs));
                if (n < 0)
                    throw RuntimeError{"A"};
                const std::string &str = std::get<std::string>(lhs);
                std::string out;
                out.reserve(str.size() * n);
                for (int i = 0; i < n; ++i)
                    out += str;
                return Value(out);
            }
            /* num * str */
            if (std::holds_alternative<double>(lhs) && std::holds_alternative<std::string>(rhs))
            {
                int n = static_cast<int>(std::get<double>(lhs));
                if (n < 0)
                    throw RuntimeError{"A"};
                const std::string &str = std::get<std::string>(rhs);
                std::string out;
                out.reserve(str.size() * n);
                for (int i = 0; i < n; ++i)
                    out += str;
                return Value(out);
            }
            throw RuntimeError{"STAR: incompatible types"};

        case TokenType::MINUS:
            return Value(needNum(lhs) - needNum(rhs));
        case TokenType::SLASH:
        {
            double rd = needNum(rhs);
            if (rd == 0.0)
                throw RuntimeError{"division by zero"};
            return Value(needNum(lhs) / rd);
        }
        case TokenType::PERCENT:
        {
            double rd = needNum(rhs);
            if (rd == 0.0)
                throw RuntimeError{"division by zero"};
            return Value(std::fmod(needNum(lhs), rd));
        }
        case TokenType::CARET:
            return Value(std::pow(needNum(lhs), needNum(rhs)));
        case TokenType::EQUAL_EQUAL:
            return Value(needNum(lhs) == needNum(rhs) ? 1.0 : 0.0);
        case TokenType::BANG_EQUAL:
            return Value(needNum(lhs) != needNum(rhs) ? 1.0 : 0.0);
        case TokenType::LESS:
            return Value(needNum(lhs) < needNum(rhs) ? 1.0 : 0.0);
        case TokenType::LESS_EQUAL:
            return Value(needNum(lhs) <= needNum(rhs) ? 1.0 : 0.0);
        case TokenType::GREATER:
            return Value(needNum(lhs) > needNum(rhs) ? 1.0 : 0.0);
        case TokenType::GREATER_EQUAL:
            return Value(needNum(lhs) >= needNum(rhs) ? 1.0 : 0.0);
        case TokenType::AND:
            return Value(truthy(lhs) && truthy(rhs) ? 1.0 : 0.0);
        case TokenType::OR:
            return Value(truthy(lhs) || truthy(rhs) ? 1.0 : 0.0);
            // case TokenType::NEWLINE:
            // case TokenType::SEMICOLON:
            //     return rhs;
            // case TokenType::IF:
            //     return rhs;

        default:
            throw RuntimeError("unsupported operator");
        }
    }
    // function literal
    if (auto v = dynamic_cast<const FunctionExpr *>(e))
        return Value(std::make_shared<Function>(v->params, v->body.get()));
    // call
    if (auto v = dynamic_cast<const CallExpr *>(e))
    {
        // built-ins by name
        if (auto id = dynamic_cast<const VariableExpr *>(v->callee.get()))
        {
            auto it = builtins.find(id->name);
            if (it != builtins.end())
            {
                std::vector<Value> av;
                for (auto &a : v->args)
                    av.push_back(eval(a.get()));
                return it->second(av);
            }
        }
        Value cv = eval(v->callee.get());
        if (!std::holds_alternative<std::shared_ptr<Function>>(cv))
            throw RuntimeError{"M"};
        auto fn = std::get<std::shared_ptr<Function>>(cv);
        if (fn->params.size() != v->args.size())
            throw RuntimeError{"N"};

        // Сохраняем старые значения каждого именованного параметра
        std::unordered_map<std::string, Value> saved;
        for (auto &p : fn->params)
        {
            auto it2 = globals.find(p);
            if (it2 != globals.end())
            {
                saved[p] = it2->second;
            }
        }

        // Устанавливаем новые локальные переменные
        for (size_t i = 0; i < fn->params.size(); ++i)
        {
            globals[fn->params[i]] = eval(v->args[i].get());
        }

        Value ret;
        try
        {
            execBlock(fn->body);
        }
        catch (RetEx &r)
        {
            ret = r.v;
        }

        // Восстанавливаем старые значения, но сохраняем всё, что добавлено внутри функции
        for (auto &p : fn->params)
        {
            if (saved.find(p) != saved.end())
            {
                globals[p] = saved[p];
            }
            else
            {
                globals.erase(p);
            }
        }

        return ret;
    }
    throw RuntimeError{"P"};
}

// ────────────────────── exec(stmt) ───────────────
static void exec(const Stmt *s)
{
    if (auto b = dynamic_cast<const BlockStmt *>(s))
    {
        execBlock(b);
        return;
    }

    if (auto f = dynamic_cast<const FunctionStmt *>(s))
    {
        globals[f->name] = Value(std::make_shared<Function>(f->params, f->body.get()));
        return;
    }
    if (auto r = dynamic_cast<const ReturnStmt *>(s))
    {
        Value v = r->value ? eval(r->value.get()) : Value();
        throw RetEx(v);
    }
    if (auto i = dynamic_cast<const IfStmt *>(s))
    {
        if (truthy(eval(i->cond.get())))
            execBlock(i->thenB.get());
        else if (i->elseB)
            execBlock(i->elseB.get());
        return;
    }
    if (auto w = dynamic_cast<const WhileStmt *>(s))
    {
        while (truthy(eval(w->cond.get())))
        {
            try
            {
                execBlock(w->body.get());
            }
            catch (ContEx &)
            {
                continue;
            }
            catch (BreakEx &)
            {
                break;
            }
        }
        return;
    }
    if (auto f = dynamic_cast<const ForStmt *>(s))
    {
        Value iv = eval(f->iterable.get());
        if (!std::holds_alternative<List>(iv))
        {
            throw RuntimeError{"Q"}; // «итерируемый объект не список»
        }

        // Берём shared_ptr<RawList> из Value
        auto listPtr = std::get<List>(iv);
        // Итерируемся не по самому shared_ptr, а по *listPtr
        for (auto &el_ptr : *listPtr)
        {
            // el_ptr — это shared_ptr<Value>, поэтому разворачиваем в Value
            globals[f->var] = *el_ptr;

            try
            {
                execBlock(f->body.get());
            }
            catch (ContEx &)
            {
                continue;
            }
            catch (BreakEx &)
            {
                break;
            }
        }
        return;
    }
    if (dynamic_cast<const BreakStmt *>(s))
        throw BreakEx();
    if (dynamic_cast<const ContinueStmt *>(s))
        throw ContEx();

    if (auto e = dynamic_cast<const ExprStmt *>(s))
    {
        eval(e->expr.get());
        return;
    }
}
// ────────────────────── interpret — entry point ─────
bool interpret(std::istream &in, std::ostream &out)
{
    g_in = &in;
    g_out = &out;
    globals.clear();
    regBuiltins();

    std::string src{std::istreambuf_iterator<char>(in),
                    std::istreambuf_iterator<char>()};

    try
    {
        auto tokens = Lexer(src).tokenize();
        std::cerr << "=== DUMP TOKENS ===\n";
        for (auto &tk : tokens)
        {
            std::cerr << "[" << tk.lexeme << "," << (int)tk.type << "] ";
        }
        std::cerr << "\n=== END TOKENS ===\n";
        Parser P(tokens);
        auto prog = P.parse();
        for (auto &st : prog)
            exec(st.get());
        return true;
    }
    catch (const std::exception &e)
    {
        std::cerr << "*** RUNTIME EXC: " << e.what() << '\n';
        out << "EXCEPTION: " << e.what() << '\n';
        return false;
    }
}
