#include "interpreter.h"
#include <cctype>
#include <cmath>
#include <iostream>
#include <functional>
#include <sstream>
#include <algorithm>
#include <optional>



RuntimeError::RuntimeError(const std::string &msg)
    : message(msg)
{
}

const char *RuntimeError::what() const noexcept
{
    return message.c_str();
}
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

    adv();

    std::string value;
    for (int i = static_cast<int>(start_) + 1; i < static_cast<int>(current_) - 1; ++i)
    {
        char c = source_[i];
        if (c == '\\' && i + 1 < static_cast<int>(current_) - 1)
        {
            char next = source_[i + 1];
            switch (next)
            {
            case 'n':
                value.push_back('\n');
                break;
            case 't':
                value.push_back('\t');
                break;
            case 'r':
                value.push_back('\r');
                break;
            case '"':
                value.push_back('"');
                break;
            case '\\':
                value.push_back('\\');
                break;
            default:
                value.push_back(next);
                break;
            }
            i++;
        }
        else
        {
            value.push_back(c);
        }
    }

    tokens_.push_back({TokenType::STRING, value, line_});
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

    if (peek() == 'e' || peek() == 'E')
    {
        char next1 = peek2();
        if (isdigit(next1) || ((next1 == '+' || next1 == '-') && isdigit(source_[current_ + 2])))
        {
            adv();

            if (peek() == '+' || peek() == '-')
                adv();

            if (!isdigit(peek()))
                throw std::runtime_error("Invalid exponent in number");

            while (isdigit(peek()))
                adv();
        }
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
    case ':':
        add(TokenType::COLON);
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

std::vector<std::unique_ptr<Stmt>> Parser::parse()
{
    std::vector<std::unique_ptr<Stmt>> prog;
    while (!atEnd())
    {
        if (auto s = decl())
        {
            prog.push_back(std::move(s));
        }
    }
    return prog;
}

std::unique_ptr<Stmt> Parser::decl()
{
    while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON) || match(TokenType::COMMA))
    {
    }
    if (atEnd())
        return nullptr;
    if (match(TokenType::FUNCTION))
    {
        return funcDecl();
    }
    return stmt();
}

std::unique_ptr<Stmt> Parser::stmt()
{
    while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON) || match(TokenType::COMMA))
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
    std::vector<std::unique_ptr<Stmt>> stmts;
    for (;;)
    {
        while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON) || match(TokenType::COMMA))
        {
        }
        if (check(TokenType::END) || check(TokenType::ELSE) || atEnd())
        {
            break;
        }
        if (auto s = decl())
        {
            stmts.push_back(std::move(s));
        }
    }
    if (check(TokenType::END))
    {
        need(TokenType::END, "expect 'end'");
    }
    return std::make_unique<BlockStmt>(std::move(stmts));
}

std::unique_ptr<Stmt> Parser::ifStmt()
{
    auto cond = expr();
    bool hasThen = match(TokenType::THEN);
    bool isMultiLine = hasThen && match(TokenType::NEWLINE);
    std::unique_ptr<BlockStmt> thenB;

    if (isMultiLine)
    {
        thenB = block();
    }
    else if (hasThen)
    {
        auto singleThen = stmt();
        {
            std::vector<std::unique_ptr<Stmt>> v;
            v.push_back(std::move(singleThen));
            thenB = std::make_unique<BlockStmt>(std::move(v));
        }
        std::unique_ptr<BlockStmt> elseB = nullptr;
        if (match(TokenType::ELSE))
        {
            auto singleElse = stmt();
            std::vector<std::unique_ptr<Stmt>> ve;
            ve.push_back(std::move(singleElse));
            elseB = std::make_unique<BlockStmt>(std::move(ve));
        }
        need(TokenType::END, "expect 'end' after single-line if");
        need(TokenType::IF, "expect 'if' after end");
        return std::make_unique<IfStmt>(std::move(cond), std::move(thenB), std::move(elseB));
    }
    else
    {
        thenB = block();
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
                auto singleElseIf = stmt();
                std::vector<std::unique_ptr<Stmt>> tmp;
                tmp.push_back(std::move(singleElseIf));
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
    auto cond = expr();
    auto body = block();
    if (check(TokenType::WHILE))
    {
        adv();
    }
    return std::make_unique<WhileStmt>(std::move(cond), std::move(body));
}

std::unique_ptr<Stmt> Parser::forStmt()
{
    while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON) || match(TokenType::COMMA))
    {
    }
    auto var = need(TokenType::IDENTIFIER, "loop var").lexeme;
    need(TokenType::IN, "expect 'in' after loop variable");
    auto iterable = expr();
    auto body = block();
    if (check(TokenType::FOR))
    {
        adv();
    }
    return std::make_unique<ForStmt>(std::move(var), std::move(iterable), std::move(body));
}

std::unique_ptr<Stmt> Parser::returnStmt()
{
    std::unique_ptr<Expr> value = nullptr;
    if (!check(TokenType::NEWLINE) && !check(TokenType::SEMICOLON) && !check(TokenType::COMMA))
    {
        value = expr();
    }
    match(TokenType::SEMICOLON) || match(TokenType::NEWLINE) || match(TokenType::COMMA);
    return std::make_unique<ReturnStmt>(std::move(value));
}

std::unique_ptr<Stmt> Parser::exprStmt()
{
    auto e = expr();
    match(TokenType::SEMICOLON) || match(TokenType::NEWLINE) || match(TokenType::COMMA);
    return std::make_unique<ExprStmt>(std::move(e));
}

std::unique_ptr<Stmt> Parser::funcDecl()
{
    auto name = need(TokenType::IDENTIFIER, "expect function name").lexeme;
    need(TokenType::LEFT_PAREN, "expect '(' after function name");
    std::vector<std::string> params;
    if (!check(TokenType::RIGHT_PAREN))
    {
        do
        {
            params.push_back(need(TokenType::IDENTIFIER, "expect parameter name").lexeme);
        } while (match(TokenType::COMMA));
    }
    need(TokenType::RIGHT_PAREN, "expect ')'");
    auto body = block();
    if (check(TokenType::FUNCTION))
    {
        adv();
    }
    return std::make_unique<FunctionStmt>(name, std::move(params), std::move(body));
}

std::unique_ptr<Expr> Parser::expr() { return assign(); }
std::unique_ptr<Expr> Parser::assign()
{
    while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON) || match(TokenType::COMMA))
    {
    }
    auto left = lor();
    if (match(TokenType::EQUAL) || match(TokenType::PLUS_EQUAL) || match(TokenType::MINUS_EQUAL) || match(TokenType::STAR_EQUAL) || match(TokenType::SLASH_EQUAL) || match(TokenType::PERCENT_EQUAL) || match(TokenType::CARET_EQUAL))
    {
        TokenType op = prev().type;
        while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON) || match(TokenType::COMMA))
        {
        }
        auto right = assign();
        return std::make_unique<BinaryExpr>(std::move(left), op, std::move(right));
    }
    return left;
}

std::unique_ptr<Expr> Parser::lor()
{
    while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON) || match(TokenType::COMMA))
    {
    }
    auto expr_node = land();
    while (match(TokenType::OR))
    {
        TokenType op = prev().type;
        while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON) || match(TokenType::COMMA))
        {
        }
        auto right = land();
        expr_node = std::make_unique<BinaryExpr>(std::move(expr_node), op, std::move(right));
    }
    return expr_node;
}

std::unique_ptr<Expr> Parser::land()
{
    while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON) || match(TokenType::COMMA))
    {
    }
    auto expr_node = equality();
    while (match(TokenType::AND))
    {
        TokenType op = prev().type;
        while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON) || match(TokenType::COMMA))
        {
        }
        auto right = equality();
        expr_node = std::make_unique<BinaryExpr>(std::move(expr_node), op, std::move(right));
    }
    return expr_node;
}

std::unique_ptr<Expr> Parser::equality()
{
    while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON) || match(TokenType::COMMA))
    {
    }
    auto expr_node = compare();
    while (match(TokenType::EQUAL_EQUAL) || match(TokenType::BANG_EQUAL))
    {
        TokenType op = prev().type;
        while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON) || match(TokenType::COMMA))
        {
        }
        auto right = compare();
        expr_node = std::make_unique<BinaryExpr>(std::move(expr_node), op, std::move(right));
    }
    return expr_node;
}

std::unique_ptr<Expr> Parser::compare()
{
    while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON) || match(TokenType::COMMA))
    {
    }
    auto expr_node = term();
    while (match(TokenType::LESS) || match(TokenType::LESS_EQUAL) || match(TokenType::GREATER) || match(TokenType::GREATER_EQUAL))
    {
        TokenType op = prev().type;
        while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON) || match(TokenType::COMMA))
        {
        }
        auto right = term();
        expr_node = std::make_unique<BinaryExpr>(std::move(expr_node), op, std::move(right));
    }
    return expr_node;
}

std::unique_ptr<Expr> Parser::term()
{
    while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON) || match(TokenType::COMMA))
    {
    }
    auto expr_node = factor();
    while (match(TokenType::PLUS) || match(TokenType::MINUS))
    {
        TokenType op = prev().type;
        while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON) || match(TokenType::COMMA))
        {
        }
        auto right = factor();
        expr_node = std::make_unique<BinaryExpr>(std::move(expr_node), op, std::move(right));
    }
    return expr_node;
}

std::unique_ptr<Expr> Parser::factor()
{
    while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON) || match(TokenType::COMMA))
    {
    }
    auto expr_node = power();
    while (match(TokenType::STAR) || match(TokenType::SLASH) || match(TokenType::PERCENT))
    {
        TokenType op = prev().type;
        while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON) || match(TokenType::COMMA))
        {
        }
        auto right = power();
        expr_node = std::make_unique<BinaryExpr>(std::move(expr_node), op, std::move(right));
    }
    return expr_node;
}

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

std::unique_ptr<Expr> Parser::unary()
{
    if (match(TokenType::NOT) || match(TokenType::BANG) || match(TokenType::MINUS))
    {
        TokenType op = prev().type;
        auto right = unary();
        return std::make_unique<UnaryExpr>(op, std::move(right));
    }
    return primary();
}

std::unique_ptr<Expr> Parser::primary()
{
    while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON) || match(TokenType::COMMA))
    {
    }

    if (match(TokenType::FUNCTION))
    {
        need(TokenType::LEFT_PAREN, "expect '(' after 'function'");
        std::vector<std::string> params;
        if (!check(TokenType::RIGHT_PAREN))
        {
            do
            {
                params.push_back(need(TokenType::IDENTIFIER, "expect parameter").lexeme);
            } while (match(TokenType::COMMA));
        }
        need(TokenType::RIGHT_PAREN, "expect ')'");
        auto body = block();
        need(TokenType::FUNCTION, "expect 'function' after function body");
        std::unique_ptr<Expr> base = std::make_unique<FunctionExpr>(std::move(params), std::move(body));
        for (;;)
        {
            if (match(TokenType::LEFT_PAREN))
            {
                base = finishCall(std::move(base));
            }
            else if (match(TokenType::LEFT_BRACKET))
            {
                auto idxExpr = expr();
                need(TokenType::RIGHT_BRACKET, "expect ']'");
                base = std::make_unique<IndexExpr>(std::move(base), std::move(idxExpr));
            }
            else
            {
                break;
            }
        }
        return base;
    }

    if (match(TokenType::NUMBER))
    {
        return std::make_unique<LiteralExpr>(std::stod(prev().lexeme));
    }
    if (match(TokenType::STRING))
    {
        return std::make_unique<LiteralExpr>(prev().lexeme);
    }
    if (match(TokenType::TRUE))
    {
        return std::make_unique<LiteralExpr>(true);
    }
    if (match(TokenType::FALSE))
    {
        return std::make_unique<LiteralExpr>(false);
    }
    if (match(TokenType::NIL))
    {
        return std::make_unique<LiteralExpr>();
    }

    std::unique_ptr<Expr> base;
    if (match(TokenType::IDENTIFIER))
    {
        base = std::make_unique<VariableExpr>(prev().lexeme);
    }
    else if (match(TokenType::LEFT_BRACKET))
    {
        std::vector<std::unique_ptr<Expr>> elements;
        if (!check(TokenType::RIGHT_BRACKET))
        {
            elements.push_back(expr());
            while (match(TokenType::COMMA))
            {
                while (match(TokenType::NEWLINE) || match(TokenType::SEMICOLON) || match(TokenType::COMMA))
                {
                }
                if (check(TokenType::RIGHT_BRACKET))
                    break;
                elements.push_back(expr());
            }
        }
        need(TokenType::RIGHT_BRACKET, "expect ']'");
        base = std::make_unique<ListExpr>(std::move(elements));
    }
    else if (match(TokenType::LEFT_PAREN))
    {
        auto inner = expr();
        need(TokenType::RIGHT_PAREN, "expect ')'");
        base = std::move(inner);
    }
    else
    {
        throw std::runtime_error("unexpected token");
    }

    for (;;)
    {
        if (match(TokenType::LEFT_PAREN))
        {
            base = finishCall(std::move(base));
        }
        else if (match(TokenType::LEFT_BRACKET))
        {
            if (match(TokenType::COLON))
            {
                std::unique_ptr<Expr> startExpr = nullptr;
                std::unique_ptr<Expr> endExpr = nullptr;

                if (!check(TokenType::RIGHT_BRACKET))
                {
                    endExpr = expr();
                }
                need(TokenType::RIGHT_BRACKET, "expect ']' after slice");
                base = std::make_unique<SliceExpr>(
                    std::move(base),
                    nullptr,
                    std::move(endExpr));
            }
            else
            {
                auto startExpr = expr();

                if (match(TokenType::COLON))
                {
                    std::unique_ptr<Expr> endExpr = nullptr;
                    if (!check(TokenType::RIGHT_BRACKET))
                    {
                        endExpr = expr();
                    }
                    need(TokenType::RIGHT_BRACKET, "expect ']' after slice");
                    base = std::make_unique<SliceExpr>(
                        std::move(base),
                        std::move(startExpr),
                        std::move(endExpr));
                }
                else
                {
                    need(TokenType::RIGHT_BRACKET, "expect ']' after index");
                    base = std::make_unique<IndexExpr>(
                        std::move(base),
                        std::move(startExpr));
                }
            }
        }
        else
        {
            break;
        }
    }
    return base;
}

std::unique_ptr<Expr> Parser::finishCall(std::unique_ptr<Expr> callee)
{
    std::vector<std::unique_ptr<Expr>> args;
    if (!check(TokenType::RIGHT_PAREN))
    {
        do
        {
            args.push_back(expr());
        } while (match(TokenType::COMMA));
    }
    need(TokenType::RIGHT_PAREN, "expect ')'");
    return std::make_unique<CallExpr>(std::move(callee), std::move(args));
}

static std::istream *g_in = nullptr;
static std::ostream *g_out = nullptr;
static std::unordered_map<std::string, Value> globals;
using Builtin = std::function<Value(const std::vector<Value> &)>;
static std::unordered_map<std::string, Builtin> builtins;
static std::vector<std::string> callStack;

static Value eval(const Expr *e);
static void exec(const Stmt *s);

static void execBlock(const BlockStmt *b)
{
    for (auto &st : b->stmts)
        exec(st.get());
}

static void printVal(const Value &v)
{
    // 1) nil
    if (std::holds_alternative<std::monostate>(v))
    {
        *g_out << "nil";
        return;
    }

    // 2) число
    if (std::holds_alternative<double>(v))
    {
        double d = std::get<double>(v);
        if (std::trunc(d) == d)
            *g_out << static_cast<long long>(d);
        else
            *g_out << d;
        return;
    }

    // 3) строка
    if (std::holds_alternative<std::string>(v))
    {
        const auto &s = std::get<std::string>(v);
        if (s.find(' ') != std::string::npos)
            *g_out << '"' << s << '"';
        else
            *g_out << s;
        return;
    }

    // 4) список
    if (std::holds_alternative<List>(v))
    {
        auto lst = std::get<List>(v);
        *g_out << "[";
        for (size_t i = 0; i < lst->size(); ++i)
        {
            // (*lst)[i] — это shared_ptr<Value>, разыменуем:
            printVal(*(*lst)[i]);
            if (i + 1 < lst->size())
                *g_out << ", ";
        }
        *g_out << "]";
        return;
    }

    // 5) функция
    // В Value хранится std::shared_ptr<Function>
    auto fnPtr = std::get<std::shared_ptr<Function>>(v);

    // 5.1) Если у функции нет параметров — вызываем её и печатаем результат
    if (fnPtr->params.empty())
    {
        // Сохраним глобальные переменные параметров (их нет, но общий шаблон приведения вызова повторим)
        // В данном случае params.empty() == true, значит мы не должны клонировать/globals менять,
        // поскольку нет локальных имен, которые нужно сбросить или сохранить.
        Value retVal;           // сюда положим результат
        bool hasReturn = false; // флаг, что встретили return

        try
        {
            // Выполняем тело функции
            // execBlock кидает RetEx, если встретился return
            execBlock(fnPtr->body);

            // Если execBlock завершился без броска RetEx, значит return не встречался —
            // остаётся retVal = monostate (nil).
        }
        catch (RetEx &r)
        {
            hasReturn = true;
            retVal = r.v; // r.v — это Value, который был передан в return
        }
        catch (RuntimeError &err)
        {
            // Если внутри функции при исполнении возник RuntimeError,
            // просто выведем его сообщение и закончим
            *g_out << "EXCEPTION: " << err.what();
            return;
        }

        // Теперь напечатаем retVal (либо nil, если return не использовался)
        printVal(retVal);
        return;
    }

    // 5.2) Если у функции есть хотя бы один параметр — печатаем только её сигнатуру
    //     как <fn(param1, param2, ...)>
    *g_out << "<fn(";
    for (size_t i = 0; i < fnPtr->params.size(); ++i)
    {
        *g_out << fnPtr->params[i];
        if (i + 1 < fnPtr->params.size())
            *g_out << ", ";
    }
    *g_out << ")>";
}

static void regBuiltins()
{
    if (!builtins.empty())
        return;

    builtins["print"] = [](const std::vector<Value> &a) -> Value
    {
        if (a.empty())
            return Value(0.0);

        printVal(a[0]);

        for (size_t i = 1; i < a.size(); ++i)
        {
            *g_out << " ";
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
        const auto &listPtr = std::get<List>(a[0]);
        std::string delim = a.size() > 1 ? std::get<std::string>(a[1]) : "";
        std::ostringstream ss;

        for (size_t i = 0; i < listPtr->size(); ++i)
        {
            const Value &el = *(*listPtr)[i];

            if (std::holds_alternative<double>(el))
            {
                double d = std::get<double>(el);
                if (std::trunc(d) == d)
                {
                    ss << static_cast<long long>(d);
                }
                else
                {
                    ss << d;
                }
            }
            else if (std::holds_alternative<std::string>(el))
            {
                ss << std::get<std::string>(el);
            }
            else
            {
                throw RuntimeError{"join: unsupported element type"};
            }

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
    builtins["len"] = [](const std::vector<Value> &a) -> Value
    {
        if (std::holds_alternative<std::string>(a[0]))
        {
            return Value(static_cast<double>(std::get<std::string>(a[0]).size()));
        }
        else if (std::holds_alternative<List>(a[0]))
        {
            auto listPtr = std::get<List>(a[0]);
            return Value(static_cast<double>(listPtr->size()));
        }
        else
        {
            throw RuntimeError{"len: unsupported type"};
        }
    };
    builtins["range"] = [](const std::vector<Value> &a) -> Value
    {
        double start, stop, step;
        if (a.size() == 1)
        {
            if (!std::holds_alternative<double>(a[0]))
                throw RuntimeError{"range: expected numeric argument"};
            start = 0.0;
            stop = std::get<double>(a[0]);
            step = 1.0;
        }
        else if (a.size() >= 2)
        {
            if (!std::holds_alternative<double>(a[0]) || !std::holds_alternative<double>(a[1]))
                throw RuntimeError{"range: expected numeric arguments"};
            start = std::get<double>(a[0]);
            stop = std::get<double>(a[1]);
            step = (a.size() > 2
                        ? (std::holds_alternative<double>(a[2]) ? std::get<double>(a[2])
                                                                : throw RuntimeError{"range: expected numeric step"})
                        : 1.0);
        }
        else
        {
            throw RuntimeError{"range: expected at least one argument"};
        }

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
    builtins["push"] = [](const std::vector<Value> &a) -> Value
    {
        if (!std::holds_alternative<List>(a[0]))
        {
            throw RuntimeError{"push: first argument is not a list"};
        }
        auto listPtr = std::get<List>(a[0]);
        listPtr->push_back(std::make_shared<Value>(a[1]));
        return Value(listPtr);
    };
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
        Value result = *listPtr->back();
        listPtr->pop_back();
        return result;
    };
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
    builtins["sort"] = [](const std::vector<Value> &a) -> Value
    {
        if (!std::holds_alternative<List>(a[0]))
        {
            throw RuntimeError{"sort: first argument is not a list"};
        }
        auto listPtr = std::get<List>(a[0]);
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
    builtins["stacktrace"] = [](const std::vector<Value> &) -> Value
    {
        return Value(std::make_shared<RawList>());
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
        double v = std::get<double>(a[0]);
        if (v >= 0.0)
        {
            return Value(std::floor(v + 0.5));
        }
        else
        {
            return Value(std::ceil(v - 0.5));
        }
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
            return Value();
        return Value(x);
    };
    builtins["to_string"] = [](const std::vector<Value> &a) -> Value
    {
        if (a.size() != 1 || !std::holds_alternative<double>(a[0]))
            throw RuntimeError{"to_string: expected one numeric argument"};
        return Value(std::to_string(std::get<double>(a[0])));
    };
    builtins["stacktrace"] = [](const std::vector<Value> &args) -> Value
    {
        if (!args.empty())
            throw RuntimeError{"stacktrace() takes no arguments"};

        auto resultList = std::make_shared<RawList>();
        for (const auto &funcName : callStack)
        {
            auto cell = std::make_shared<Value>(funcName);
            resultList->push_back(cell);
        }
        return Value(resultList);
    };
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
        auto listPtr = std::get<List>(v);
        return (!listPtr->empty()) ? 1.0 : 0.0;
    }
    return 1.0;
}

static Value eval(const Expr *e)
{
    if (auto v = dynamic_cast<const VariableExpr *>(e))
    {
        auto it = globals.find(v->name);
        if (it == globals.end())
            return Value();
        return it->second;
    }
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
    if (auto v = dynamic_cast<const ListExpr *>(e))
    {
        auto raw = std::make_shared<RawList>();
        for (auto &el : v->elems)
        {
            Value elemValue = eval(el.get());
            raw->push_back(std::make_shared<Value>(std::move(elemValue)));
        }
        return Value(raw);
    }
    if (auto v = dynamic_cast<const IndexExpr *>(e))
    {
        Value objV = eval(v->obj.get());
        Value idxV = eval(v->idx.get());

        if (std::holds_alternative<std::string>(objV) && std::holds_alternative<double>(idxV))
        {
            const std::string &s = std::get<std::string>(objV);
            long long idx = static_cast<long long>(std::get<double>(idxV));
            if (idx < 0)
                idx += static_cast<long long>(s.size());
            if (idx < 0 || idx >= static_cast<long long>(s.size()))
                throw RuntimeError{"Indexing: index out of bounds."};
            return Value(std::string(1, s[idx]));
        }

        if (!std::holds_alternative<List>(objV) || !std::holds_alternative<double>(idxV))
        {
            throw RuntimeError{"Indexing: first argument is not a list or second is not a number."};
        }
        auto listPtr = std::get<List>(objV);
        size_t i = static_cast<size_t>(std::get<double>(idxV));
        if (i >= listPtr->size())
        {
            throw RuntimeError{"Indexing: index out of bounds."};
        }
        return *(*listPtr)[i];
    }
    if (auto s = dynamic_cast<const SliceExpr *>(e))
    {
        Value objV = eval(s->obj.get());

        std::optional<long long> startIdx, endIdx;
        if (s->start)
        {
            Value v = eval(s->start.get());
            if (!std::holds_alternative<double>(v))
                throw RuntimeError{"Slice: start is not a number"};
            startIdx = static_cast<long long>(std::get<double>(v));
        }
        if (s->end)
        {
            Value v = eval(s->end.get());
            if (!std::holds_alternative<double>(v))
                throw RuntimeError{"Slice: end is not a number"};
            endIdx = static_cast<long long>(std::get<double>(v));
        }

        if (std::holds_alternative<std::string>(objV))
        {
            std::string str = std::get<std::string>(objV);
            long long len = static_cast<long long>(str.size());

            long long iStart = startIdx.value_or(0LL);
            long long iEnd = endIdx.value_or(len);

            if (iStart < 0)
                iStart += len;
            if (iEnd < 0)
                iEnd += len;

            iStart = std::clamp(iStart, 0LL, len);
            iEnd = std::clamp(iEnd, 0LL, len);

            if (iStart > iEnd)
                return Value(std::string(""));

            return Value(str.substr(
                static_cast<size_t>(iStart),
                static_cast<size_t>(iEnd - iStart)));
        }

        if (std::holds_alternative<List>(objV))
        {
            auto listPtr = std::get<List>(objV);
            long long len = static_cast<long long>(listPtr->size());

            long long iStart = startIdx.value_or(0LL);
            long long iEnd = endIdx.value_or(len);

            if (iStart < 0)
                iStart += len;
            if (iEnd < 0)
                iEnd += len;

            iStart = std::clamp(iStart, 0LL, len);
            iEnd = std::clamp(iEnd, 0LL, len);

            if (iStart > iEnd)
            {
                return Value(std::make_shared<RawList>());
            }
            auto newList = std::make_shared<RawList>();
            for (long long k = iStart; k < iEnd; ++k)
            {
                newList->push_back((*listPtr)[static_cast<size_t>(k)]);
            }
            return Value(newList);
        }

        throw RuntimeError{"Slice: object is neither string nor list"};
    }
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
    if (auto b = dynamic_cast<const BinaryExpr *>(e))
    {
        switch (b->op)
        {
        case TokenType::EQUAL:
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
            {
                globals[name] = rhs;
                return rhs;
            }

            auto it = globals.find(name);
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
            if (std::holds_alternative<List>(lhs) && std::holds_alternative<List>(rhs))
            {
                auto l1 = std::get<List>(lhs);
                auto l2 = std::get<List>(rhs);
                auto newList = std::make_shared<RawList>();
                newList->reserve(l1->size() + l2->size());
                for (auto &el : *l1)
                    newList->push_back(el);
                for (auto &el : *l2)
                    newList->push_back(el);
                return Value(newList);
            }
            throw RuntimeError{"PLUS: incompatible types"};

        case TokenType::STAR:
        {
            if (std::holds_alternative<double>(lhs) && std::holds_alternative<double>(rhs))
            {
                return Value(std::get<double>(lhs) * std::get<double>(rhs));
            }
            if (std::holds_alternative<std::string>(lhs) && std::holds_alternative<double>(rhs))
            {
                const std::string &s = std::get<std::string>(lhs);
                double raw = std::get<double>(rhs);
                if (raw < 0 || std::floor(raw) != raw)
                {
                    throw RuntimeError{"STAR: incompatible types"};
                }
                int n = static_cast<int>(raw);
                std::string out;
                out.reserve(s.size() * n);
                for (int i = 0; i < n; ++i)
                    out += s;
                return Value(out);
            }
            if (std::holds_alternative<double>(lhs) && std::holds_alternative<std::string>(rhs))
            {
                double raw = std::get<double>(lhs);
                const std::string &s = std::get<std::string>(rhs);
                if (raw < 0 || std::floor(raw) != raw)
                {
                    throw RuntimeError{"STAR: incompatible types"};
                }
                int n = static_cast<int>(raw);
                std::string out;
                out.reserve(s.size() * n);
                for (int i = 0; i < n; ++i)
                    out += s;
                return Value(out);
            }
            if (std::holds_alternative<List>(lhs) && std::holds_alternative<double>(rhs))
            {
                auto l = std::get<List>(lhs);
                double raw = std::get<double>(rhs);
                if (raw < 0 || std::floor(raw) != raw)
                {
                    throw RuntimeError{"STAR: incompatible types"};
                }
                int count = static_cast<int>(raw);
                auto newList = std::make_shared<RawList>();
                newList->reserve(l->size() * count);
                for (int i = 0; i < count; ++i)
                {
                    for (auto &el : *l)
                    {
                        newList->push_back(el);
                    }
                }
                return Value(newList);
            }
            if (std::holds_alternative<double>(lhs) && std::holds_alternative<List>(rhs))
            {
                double raw = std::get<double>(lhs);
                auto l = std::get<List>(rhs);
                if (raw < 0 || std::floor(raw) != raw)
                {
                    throw RuntimeError{"STAR: incompatible types"};
                }
                int count = static_cast<int>(raw);
                auto newList = std::make_shared<RawList>();
                newList->reserve(l->size() * count);
                for (int i = 0; i < count; ++i)
                {
                    for (auto &el : *l)
                    {
                        newList->push_back(el);
                    }
                }
                return Value(newList);
            }
            throw RuntimeError{"STAR: incompatible types"};
        }
        case TokenType::MINUS:
            if (std::holds_alternative<std::string>(lhs) && std::holds_alternative<std::string>(rhs))
            {
                const std::string &s1 = std::get<std::string>(lhs);
                const std::string &s2 = std::get<std::string>(rhs);
                if (s1.size() >= s2.size() &&
                    s1.compare(s1.size() - s2.size(), s2.size(), s2) == 0)
                {
                    return Value(s1.substr(0, s1.size() - s2.size()));
                }
                else
                {
                    return Value(s1);
                }
            }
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
        {
            if (std::holds_alternative<std::monostate>(lhs) ||
                std::holds_alternative<std::monostate>(rhs))
            {
                bool eq = std::holds_alternative<std::monostate>(lhs) &&
                          std::holds_alternative<std::monostate>(rhs);
                return Value(eq ? 1.0 : 0.0);
            }
            if (lhs.index() != rhs.index())
            {
                return Value(0.0);
            }
            if (auto pl = std::get_if<double>(&lhs))
            {
                return Value((*pl == std::get<double>(rhs)) ? 1.0 : 0.0);
            }
            if (auto pl = std::get_if<std::string>(&lhs))
            {
                return Value((*pl == std::get<std::string>(rhs)) ? 1.0 : 0.0);
            }
            if (auto pl = std::get_if<List>(&lhs))
            {
                return Value((*pl == std::get<List>(rhs)) ? 1.0 : 0.0);
            }
            if (auto pl = std::get_if<std::shared_ptr<Function>>(&lhs))
            {
                return Value((*pl == std::get<std::shared_ptr<Function>>(rhs)) ? 1.0 : 0.0);
            }
            return Value(0.0);
        }

        case TokenType::BANG_EQUAL:
        {
            if (std::holds_alternative<std::monostate>(lhs) ||
                std::holds_alternative<std::monostate>(rhs))
            {
                bool eq = std::holds_alternative<std::monostate>(lhs) &&
                          std::holds_alternative<std::monostate>(rhs);
                return Value(eq ? 0.0 : 1.0);
            }
            if (lhs.index() != rhs.index())
            {
                return Value(1.0);
            }
            if (auto pl = std::get_if<double>(&lhs))
            {
                return Value((*pl != std::get<double>(rhs)) ? 1.0 : 0.0);
            }
            if (auto pl = std::get_if<std::string>(&lhs))
            {
                return Value((*pl != std::get<std::string>(rhs)) ? 1.0 : 0.0);
            }
            if (auto pl = std::get_if<List>(&lhs))
            {
                return Value((*pl != std::get<List>(rhs)) ? 1.0 : 0.0);
            }
            if (auto pl = std::get_if<std::shared_ptr<Function>>(&lhs))
            {
                return Value((*pl != std::get<std::shared_ptr<Function>>(rhs)) ? 1.0 : 0.0);
            }
            return Value(1.0);
        }
        case TokenType::LESS:
            if (std::holds_alternative<std::string>(lhs) && std::holds_alternative<std::string>(rhs))
            {
                const auto &s1 = std::get<std::string>(lhs);
                const auto &s2 = std::get<std::string>(rhs);
                return Value((s1 < s2) ? 1.0 : 0.0);
            }
            return Value(needNum(lhs) < needNum(rhs) ? 1.0 : 0.0);

        case TokenType::LESS_EQUAL:
            if (std::holds_alternative<std::string>(lhs) && std::holds_alternative<std::string>(rhs))
            {
                const auto &s1 = std::get<std::string>(lhs);
                const auto &s2 = std::get<std::string>(rhs);
                return Value((s1 <= s2) ? 1.0 : 0.0);
            }
            return Value(needNum(lhs) <= needNum(rhs) ? 1.0 : 0.0);

        case TokenType::GREATER:
            if (std::holds_alternative<std::string>(lhs) && std::holds_alternative<std::string>(rhs))
            {
                const auto &s1 = std::get<std::string>(lhs);
                const auto &s2 = std::get<std::string>(rhs);
                return Value((s1 > s2) ? 1.0 : 0.0);
            }
            return Value(needNum(lhs) > needNum(rhs) ? 1.0 : 0.0);

        case TokenType::GREATER_EQUAL:
            if (std::holds_alternative<std::string>(lhs) && std::holds_alternative<std::string>(rhs))
            {
                const auto &s1 = std::get<std::string>(lhs);
                const auto &s2 = std::get<std::string>(rhs);
                return Value((s1 >= s2) ? 1.0 : 0.0);
            }
            return Value(needNum(lhs) >= needNum(rhs) ? 1.0 : 0.0);

        case TokenType::AND:
            return Value(truthy(lhs) && truthy(rhs) ? 1.0 : 0.0);
        case TokenType::OR:
            return Value(truthy(lhs) || truthy(rhs) ? 1.0 : 0.0);
        default:
            throw RuntimeError("unsupported operator");
        }
    }
    if (auto v = dynamic_cast<const FunctionExpr *>(e))
        return Value(std::make_shared<Function>(v->params, v->body.get()));
    if (auto v = dynamic_cast<const CallExpr *>(e))
    {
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

        std::unordered_map<std::string, Value> saved;
        for (auto &p : fn->params)
        {
            auto it2 = globals.find(p);
            if (it2 != globals.end())
            {
                saved[p] = it2->second;
            }
        }
        for (size_t i = 0; i < fn->params.size(); ++i)
        {
            globals[fn->params[i]] = eval(v->args[i].get());
        }

        std::string funcName;
        if (auto id2 = dynamic_cast<const VariableExpr *>(v->callee.get()))
        {
            funcName = id2->name;
        }
        else
        {
            funcName = "<anonymous>";
        }
        callStack.push_back(funcName);

        Value ret;
        try
        {
            execBlock(fn->body);
        }
        catch (RetEx &r)
        {
            ret = r.v;
        }
        callStack.pop_back();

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
            throw RuntimeError{"Q"};
        }

        auto listPtr = std::get<List>(iv);
        for (auto &el_ptr : *listPtr)
        {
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
