*// TransactionLog.cpp
#include "TransactionLog.h"

const char* txnTypeToString(TxnType t) {
    switch (t) {
        case TXN_OPENING: return "OPENING";
        case TXN_IN:      return "STOCK-IN";
        case TXN_OUT:     return "STOCK-OUT";   
        case TXN_ADJUST:  return "ADJUST";
    }
    return "UNKNOWN";
}

bool txnTypeFromString(const std::string& s, TxnType& t) {
    if (s == "OPENING")   { t = TXN_OPENING; return true; }
    if (s == "STOCK-IN")  { t = TXN_IN;      return true; }
    if (s == "STOCK-OUT") { t = TXN_OUT;     return true; }
    if (s == "ADJUST")    { t = TXN_ADJUST;  return true; }
    return false;
}

TransactionLog::TransactionLog() : head_(0), tail_(0), count_(0), nextId_(1) {}
TransactionLog::~TransactionLog() { clear(); }

void TransactionLog::clear() {
    while (head_) { TxnNode* n = head_->next; delete head_; head_ = n; }
    tail_ = 0; count_ = 0; nextId_ = 1;
}

void TransactionLog::append(const Transaction& t) {
    TxnNode* node = new TxnNode(t);
    if (!head_) head_ = tail_ = node;
    else { tail_->next = node; tail_ = node; }
    ++count_;
    if (t.txnId >= nextId_) nextId_ = t.txnId + 1;
}

void TransactionLog::record(int productId, const std::string& name, TxnType type,
                            int change, int balanceAfter) {
    Transaction t;
    t.txnId        = nextId_;
    t.productId    = productId;
    t.productName  = name;
    t.type         = type;
    t.change       = change;
    t.balanceAfter = balanceAfter;
    t.timestamp    = time(0);
    append(t);
}

int TransactionLog::size() const { return count_; }
const TxnNode* TransactionLog::head() const { return head_; }
