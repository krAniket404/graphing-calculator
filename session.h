

#ifndef SESSION_H
#define SESSION_H

#include <map>
#include "analysis.h"

class Session {
    Viewport view_;                          
    Canvas canvas_;
    Analyzer analyzer_;
    std::vector<PlottedFunction*> curves_;   
    bool autoView_ = true;
    Analyzer::Result last_;

    void freeAll();
    int freeStyle() const;                   
public:
    static const std::size_t MAX_GRAPHS = 4;

    Session();
    ~Session();
    Session(const Session&) = delete;        
    Session& operator=(const Session&) = delete;

    void addGraph(const std::string& expr);
    void replaceGraph(std::size_t index, const std::string& expr);
    void removeGraph(std::size_t index);
    void setAutoView() { autoView_ = true; }
    void setManualView(const Viewport& v) { view_ = v; autoView_ = false; }

    void refresh();                          
    void show(std::ostream& out, bool withAnalysis = true) const;

    std::size_t count() const { return curves_.size(); }
    const std::vector<PlottedFunction*>& curves() const { return curves_; }
    const Viewport& view() const { return view_; }
    bool autoView() const { return autoView_; }
    const Analyzer& analyzer() const { return analyzer_; }

    void run();                              
    friend class GraphStore;                 
};


class GraphStore {
    struct Record { Viewport view; bool autoView = true; std::vector<std::string> exprs; };
    std::string path_;
    std::map<std::string, Record> records_;
    void readAll();
    void writeAll() const;
public:
    explicit GraphStore(const std::string& path = "graphs.db") : path_(path) { readAll(); }
    void save(const std::string& name, const Session& s);
    void load(const std::string& name, Session& s) const;
    std::vector<std::string> names() const;
};

#endif
