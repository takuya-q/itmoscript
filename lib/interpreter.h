#pragma once
#include <istream>
#include <ostream>
#include <sstream>
#include <string>
#include <vector>
#include <memory>
#include <variant>
#include <unordered_map>

struct RuntimeError : public std::exception
{
    explicit RuntimeError(const std::string &msg);
    const char *what() const noexcept override;

private:
    std::string message;
};

inline std::istringstream &operator<<(std::istringstream &in,
                                      const std::string &s)
{
    in.str(in.str() + s);
    return in;
}
inline std::istringstream &operator<<(std::istringstream &in,
                                      const char *s)
{
    in.str(in.str() + s);
    return in;
}

enum class TokenType
{
    LEFT_PAREN,
    RIGHT_PAREN,
    LEFT_BRACE,
    RIGHT_BRACE,
    LEFT_BRACKET,
    RIGHT_BRACKET,
    COMMA,
    DOT,
    COLON,
    SEMICOLON,
    PLUS,
    MINUS,
    STAR,
    SLASH,
    PERCENT,
    CARET,
    PLUS_EQUAL,
    MINUS_EQUAL,
    STAR_EQUAL,
    SLASH_EQUAL,
    PERCENT_EQUAL,
    CARET_EQUAL,
    BANG,
    BANG_EQUAL,
    EQUAL,
    EQUAL_EQUAL,
    LESS,
    LESS_EQUAL,
    GREATER,
    GREATER_EQUAL,
    IDENTIFIER,
    STRING,
    NUMBER,
    TRUE,
    FALSE,
    NIL,
    AND,
    OR,
    NOT,
    IF,
    ELSE,
    THEN,
    WHILE,
    FOR,
    IN,
    BREAK,
    CONTINUE,
    FUNCTION,
    RETURN,
    END,
    NEWLINE,
    END_OF_FILE
};
struct Token
{
    TokenType type;
    std::string lexeme;
    int line;
};

class Lexer
{
public:
    explicit Lexer(std::string src);
    std::vector<Token> tokenize();

private:
    std::string source_;
    std::vector<Token> tokens_;
    std::size_t start_ = 0, current_ = 0;
    int line_ = 1;
    bool atEnd() const;
    char adv();
    char peek() const;
    char peek2() const;
    void add(TokenType t);
    void scan();
    void skipWS();
    void number();
    void string();
    void identifier();
    TokenType kw(const std::string &) const;
};

struct Expr
{
    virtual ~Expr() = default;
};
struct Stmt
{
    virtual ~Stmt() = default;
};

struct LiteralExpr : Expr
{
    enum class Kind
    {
        NIL,
        NUM,
        BOOL,
        STR
    } kind;
    double num = 0;
    bool boolean = false;
    std::string str;
    LiteralExpr();
    explicit LiteralExpr(double v);
    explicit LiteralExpr(bool b);
    explicit LiteralExpr(std::string s);
};
struct VariableExpr : Expr
{
    std::string name;
    explicit VariableExpr(std::string n);
};
struct ListExpr : Expr
{
    std::vector<std::unique_ptr<Expr>> elems;
    explicit ListExpr(std::vector<std::unique_ptr<Expr>> e);
};
struct IndexExpr : Expr
{
    std::unique_ptr<Expr> obj, idx;
    IndexExpr(std::unique_ptr<Expr> o, std::unique_ptr<Expr> i);
};
struct SliceExpr : Expr
{
    std::unique_ptr<Expr> obj;
    std::unique_ptr<Expr> start, end;
    SliceExpr(std::unique_ptr<Expr> o,
              std::unique_ptr<Expr> s,
              std::unique_ptr<Expr> e)
        : obj(std::move(o)), start(std::move(s)), end(std::move(e)) {}
};

struct UnaryExpr : Expr
{
    TokenType op;
    std::unique_ptr<Expr> right;
    UnaryExpr(TokenType o, std::unique_ptr<Expr> r);
};
struct BinaryExpr : Expr
{
    std::unique_ptr<Expr> left;
    TokenType op;
    std::unique_ptr<Expr> right;
    BinaryExpr(std::unique_ptr<Expr> l, TokenType o, std::unique_ptr<Expr> r);
};
struct CallExpr : Expr
{
    std::unique_ptr<Expr> callee;
    std::vector<std::unique_ptr<Expr>> args;
    CallExpr(std::unique_ptr<Expr> c,
             std::vector<std::unique_ptr<Expr>> a);
};
struct BlockStmt;
struct FunctionExpr : Expr
{
    std::vector<std::string> params;
    std::unique_ptr<BlockStmt> body;
    FunctionExpr(std::vector<std::string> p,
                 std::unique_ptr<BlockStmt> b);
};

struct ExprStmt : Stmt
{
    std::unique_ptr<Expr> expr;
    explicit ExprStmt(std::unique_ptr<Expr> e);
};
struct ReturnStmt : Stmt
{
    std::unique_ptr<Expr> value;
    explicit ReturnStmt(std::unique_ptr<Expr> v);
};
struct BlockStmt : Stmt
{
    std::vector<std::unique_ptr<Stmt>> stmts;
    explicit BlockStmt(std::vector<std::unique_ptr<Stmt>> s);
};
struct IfStmt : Stmt
{
    std::unique_ptr<Expr> cond;
    std::unique_ptr<BlockStmt> thenB, elseB;
    IfStmt(std::unique_ptr<Expr> c,
           std::unique_ptr<BlockStmt> t,
           std::unique_ptr<BlockStmt> e);
};
struct WhileStmt : Stmt
{
    std::unique_ptr<Expr> cond;
    std::unique_ptr<BlockStmt> body;
    WhileStmt(std::unique_ptr<Expr> c, std::unique_ptr<BlockStmt> b);
};
struct ForStmt : Stmt
{
    std::string var;
    std::unique_ptr<Expr> iterable;
    std::unique_ptr<BlockStmt> body;
    ForStmt(std::string v, std::unique_ptr<Expr> it,
            std::unique_ptr<BlockStmt> b);
};
struct BreakStmt : Stmt
{
};
struct ContinueStmt : Stmt
{
};
struct FunctionStmt : Stmt
{
    std::string name;
    std::vector<std::string> params;
    std::unique_ptr<BlockStmt> body;
    FunctionStmt(std::string n, std::vector<std::string> p,
                 std::unique_ptr<BlockStmt> b);
};

class Parser
{
public:
    explicit Parser(const std::vector<Token> &);
    std::vector<std::unique_ptr<Stmt>> parse();

private:
    const Token &peek() const;
    const Token &prev() const;
    Token adv();
    bool atEnd() const;
    bool check(TokenType) const;
    bool match(TokenType);
    Token need(TokenType, const char *);

    std::unique_ptr<Stmt> decl();
    std::unique_ptr<Stmt> stmt();
    std::unique_ptr<BlockStmt> block();
    std::unique_ptr<Stmt> ifStmt();
    std::unique_ptr<Stmt> whileStmt();
    std::unique_ptr<Stmt> forStmt();
    std::unique_ptr<Stmt> returnStmt();
    std::unique_ptr<Stmt> exprStmt();
    std::unique_ptr<Stmt> funcDecl();

    std::unique_ptr<Expr> expr();
    std::unique_ptr<Expr> assign();
    std::unique_ptr<Expr> lor();
    std::unique_ptr<Expr> land();
    std::unique_ptr<Expr> equality();
    std::unique_ptr<Expr> compare();
    std::unique_ptr<Expr> term();
    std::unique_ptr<Expr> factor();
    std::unique_ptr<Expr> power();
    std::unique_ptr<Expr> unary();
    std::unique_ptr<Expr> primary();
    std::unique_ptr<Expr> finishCall(std::unique_ptr<Expr>);

    const std::vector<Token> &tk;
    size_t idx = 0;
};

struct Function
{
    std::vector<std::string> params;
    const BlockStmt *body;
    Function(std::vector<std::string> p, const BlockStmt *b);
};
struct Value;
using RawList = std::vector<std::shared_ptr<Value>>;
using List = std::shared_ptr<RawList>;

using ValueVar = std::variant<
    std::monostate,
    double,
    std::string,
    List,
    std::shared_ptr<Function>>;
struct Value : ValueVar
{
    using ValueVar::ValueVar;
};

class Environment {
public:

explicit Environment(std::shared_ptr<Environment> parent = nullptr)
        : parent(std::move(parent)) {}
        
    void define(const std::string &name, const Value &val) {
        values[name] = val;
    }

    Value get(const std::string &name) const {
        auto it = values.find(name);
        if (it != values.end())
            return it->second;
        if (parent)
            return parent->get(name);
        return Value();
    }

    void assign(const std::string &name, const Value &val) {
        if (values.find(name) != values.end()) {
            values[name] = val;
            return;
        }
        if (parent) {
            parent->assign(name, val);
            return;
        }
        values[name] = val;
    }

    bool has(const std::string &name) const {
        if (values.find(name) != values.end())
            return true;
        if (parent)
            return parent->has(name);
        return false;
    }

    std::shared_ptr<Environment> parent;

private:
    std::unordered_map<std::string, Value> values;
};

bool interpret(std::istream &in, std::ostream &out);
