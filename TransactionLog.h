// TransactionLog.h - Chronological log of stock transactions (singly linked list)
#ifndef TRANSACTIONLOG_H
#define TRANSACTIONLOG_H

#include <string>
#include <ctime>

enum TxnType { TXN_OPENING = 0, TXN_IN = 1, TXN_OUT = 2, TXN_ADJUST = 3 };

const char* txnTypeToString(TxnType t);
bool        txnTypeFromString(const std::string& s, TxnType& t);

struct Transaction {
    int         txnId;
    int         productId;
    std::string productName;   // copied so history stays readable after a product is deleted
    TxnType     type;
    int         change;        // signed: +units in, -units out
    int         balanceAfter;  // stock level after the transaction
    time_t      timestamp;
};

struct TxnNode {
    Transaction data;
    TxnNode*    next;
    explicit TxnNode(const Transaction& t) : data(t), next(0) {}
};

class TransactionLog {
public:
    TransactionLog();
    ~TransactionLog();

    // Create a new transaction with the next ID and append it (O(1)).
    void record(int productId, const std::string& name, TxnType type,
                int change, int balanceAfter);
    // Append an already-complete transaction (used when loading from file).
    void append(const Transaction& t);

    int  size() const;
    void clear();
    const TxnNode* head() const;

private:
    TxnNode* head_;
    TxnNode* tail_;
    int      count_;
    int      nextId_;

    TransactionLog(const TransactionLog&);
    TransactionLog& operator=(const TransactionLog&);
};

#endif
