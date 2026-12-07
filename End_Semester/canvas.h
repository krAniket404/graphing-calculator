
#ifndef CANVAS_H
#define CANVAS_H

#include "common.h"





class Viewport {
    double xmin_, xmax_, ymin_, ymax_;
public:
    Viewport(double x0 = -10, double x1 = 10, double y0 = -10, double y1 = 10)
        : xmin_(x0), xmax_(x1), ymin_(y0), ymax_(y1) {}

    Viewport& setX(double lo, double hi);   
    Viewport& setY(double lo, double hi);

    double xmin() const { return xmin_; }
    double xmax() const { return xmax_; }
    double ymin() const { return ymin_; }
    double ymax() const { return ymax_; }
    bool containsX(double x) const { return x >= xmin_ && x <= xmax_; }
    bool containsY(double y) const { return y >= ymin_ && y <= ymax_; }

    friend std::ostream& operator<<(std::ostream&, const Viewport&);
    friend std::istream& operator>>(std::istream&, Viewport&);   
};





template <typename T>
class Grid {
protected:
    int rows_, cols_;
    T* data_;
public:
    Grid(int r, int c) : rows_(r), cols_(c), data_(new T[static_cast<std::size_t>(r) * c]) {}
    Grid(const Grid& o) : rows_(o.rows_), cols_(o.cols_),
                          data_(new T[static_cast<std::size_t>(o.rows_) * o.cols_]) {
        std::copy(o.data_, o.data_ + static_cast<std::size_t>(rows_) * cols_, data_);
    }
    Grid& operator=(const Grid& o) {
        if (this == &o) return *this;                 
        T* fresh = new T[static_cast<std::size_t>(o.rows_) * o.cols_];
        std::copy(o.data_, o.data_ + static_cast<std::size_t>(o.rows_) * o.cols_, fresh);
        delete[] data_;
        data_ = fresh; rows_ = o.rows_; cols_ = o.cols_;
        return *this;
    }
    virtual ~Grid() { delete[] data_; }

    int rows() const { return rows_; }
    int cols() const { return cols_; }
    bool inside(int r, int c) const { return r >= 0 && r < rows_ && c >= 0 && c < cols_; }
    T& operator()(int r, int c) { return data_[static_cast<std::size_t>(r) * cols_ + c]; }
    const T& operator()(int r, int c) const { return data_[static_cast<std::size_t>(r) * cols_ + c]; }
};

struct Cell {
    char ch = ' ';
    int style = -1;      
    int prio = 0;        
    bool bold = false;
};



class Canvas : private Grid<Cell> {
    Viewport view_;
public:
    explicit Canvas(int rows = 40, int cols = 100);
    ~Canvas() override;

    using Grid<Cell>::rows;                
    using Grid<Cell>::cols;

    void setViewport(const Viewport& v) { view_ = v; }
    const Viewport& viewport() const { return view_; }

    void clear();
    void put(int r, int c, char ch, int style, int prio, bool bold = false);

    
    double rowOf(double y) const;
    double colOf(double x) const;
    double xAt(int col) const;
    double yAt(int row) const;
    bool toCell(double x, double y, int& r, int& c) const;

    void drawAxes();                       
    void mark(double x, double y, char ch, int style, int prio, bool bold = true);
    void vline(double x, char ch, int style, int prio);
    void hline(double y, char ch, int style, int prio);
    void line(double m, double b, char ch, int style, int prio);   

    friend std::ostream& operator<<(std::ostream&, const Canvas&);
};

double niceStep(double rough);

#endif
