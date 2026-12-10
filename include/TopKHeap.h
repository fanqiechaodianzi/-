// 成员3：TopK （二叉树实现）
#pragma once

#include <cstddef>
#include <vector>

namespace weekend {

// 文件名为项目约定的 TopKHeap.h，但核心数据结构已改为 AVL 树。
//
// 排序规则由 Compare 提供：
//   better(a, b) == true 表示 a 应排在 b 前面。
// 树中左子树全部“优于”当前节点，右子树全部“劣于”当前节点，
// 因此中序遍历天然得到从最好到最差的序列，不需要任何排序函数。
//
// 本类的节点、插入、旋转、查找和遍历全部使用原生指针和 new/delete，
// 不使用 std::map、std::set、std::priority_queue 等标准容器。
template <typename T, typename Compare>
class AvlRankTree {
private:
    struct Node {
        T value;
        int height;
        Node* left;
        Node* right;

        explicit Node(const T& nodeValue)
            : value(nodeValue), height(1), left(nullptr), right(nullptr) {}
    };

public:
    AvlRankTree() : root_(nullptr), size_(0), better_() {}

    explicit AvlRankTree(Compare better)
        : root_(nullptr), size_(0), better_(better) {}

    ~AvlRankTree() {
        clear();
    }

    // AVL 节点由裸指针管理，禁止浅拷贝，避免重复 delete。
    AvlRankTree(const AvlRankTree&) = delete;
    AvlRankTree& operator=(const AvlRankTree&) = delete;

    // 插入一个值。比较器认为两者等价时视为重复键，不插入。
    // 返回 true 表示插入成功，false 表示键已存在。
    bool insert(const T& value) {
        bool inserted = false;
        root_ = insertNode(root_, value, inserted);
        if (inserted) {
            ++size_;
        }
        return inserted;
    }

    // AVL 查找。查找路径只沿左右子树下降，时间复杂度 O(log N)。
    bool contains(const T& value) const {
        const Node* current = root_;
        while (current != nullptr) {
            if (better_(value, current->value)) {
                current = current->left;
            } else if (better_(current->value, value)) {
                current = current->right;
            } else {
                return true;
            }
        }
        return false;
    }

    // 按“最好到最差”的顺序访问全部元素。
    template <typename Visitor>
    void forEachInOrder(Visitor visitor) const {
        visitInOrder(root_, visitor);
    }

    // 利用中序遍历取前 k 个元素。遍历到第 k 个后立即停止，
    // 不构造完整排序结果，也不调用 std::sort/stable_sort。
    std::vector<T> topK(std::size_t k) const {
        std::vector<T> result;
        if (k == 0 || root_ == nullptr) {
            return result;
        }

        result.reserve(k < size_ ? k : size_);
        std::size_t visited = 0;

        auto visitor = [&result, &visited, k](const T& value) {
            result.push_back(value);
            ++visited;
            return visited < k;
        };

        visitInOrder(root_, visitor);
        return result;
    }

    void clear() {
        destroy(root_);
        root_ = nullptr;
        size_ = 0;
    }

    std::size_t size() const {
        return size_;
    }

    bool empty() const {
        return size_ == 0;
    }

    int height() const {
        return nodeHeight(root_);
    }

private:
    Node* root_;
    std::size_t size_;
    Compare better_;

    static int nodeHeight(const Node* node) {
        return node == nullptr ? 0 : node->height;
    }

    static void updateHeight(Node* node) {
        const int leftHeight = nodeHeight(node->left);
        const int rightHeight = nodeHeight(node->right);
        node->height = 1 + (leftHeight > rightHeight ? leftHeight : rightHeight);
    }

    static int balanceFactor(const Node* node) {
        return nodeHeight(node->left) - nodeHeight(node->right);
    }

    // 左旋：右孩子上升为新根。
    static Node* rotateLeft(Node* node) {
        Node* newRoot = node->right;
        node->right = newRoot->left;
        newRoot->left = node;

        updateHeight(node);
        updateHeight(newRoot);
        return newRoot;
    }

    // 右旋：左孩子上升为新根。
    static Node* rotateRight(Node* node) {
        Node* newRoot = node->left;
        node->left = newRoot->right;
        newRoot->right = node;

        updateHeight(node);
        updateHeight(newRoot);
        return newRoot;
    }

    Node* insertNode(Node* node, const T& value, bool& inserted) {
        if (node == nullptr) {
            inserted = true;
            return new Node(value);
        }

        if (better_(value, node->value)) {
            node->left = insertNode(node->left, value, inserted);
        } else if (better_(node->value, value)) {
            node->right = insertNode(node->right, value, inserted);
        } else {
            inserted = false;
            return node;
        }

        updateHeight(node);
        const int balance = balanceFactor(node);

        // LL：左子树的左孩子过高，右旋一次。
        if (balance > 1 && better_(value, node->left->value)) {
            return rotateRight(node);
        }

        // RR：右子树的右孩子过高，左旋一次。
        if (balance < -1 && better_(node->right->value, value)) {
            return rotateLeft(node);
        }

        // LR：先对左孩子左旋，再对当前节点右旋。
        if (balance > 1 && better_(node->left->value, value)) {
            node->left = rotateLeft(node->left);
            return rotateRight(node);
        }

        // RL：先对右孩子右旋，再对当前节点左旋。
        if (balance < -1 && better_(value, node->right->value)) {
            node->right = rotateRight(node->right);
            return rotateLeft(node);
        }

        return node;
    }

    template <typename Visitor>
    static bool visitInOrder(const Node* node, Visitor& visitor) {
        if (node == nullptr) {
            return true;
        }

        if (!visitInOrder(node->left, visitor)) {
            return false;
        }
        if (!visitor(node->value)) {
            return false;
        }
        return visitInOrder(node->right, visitor);
    }

    static void destroy(Node* node) {
        if (node == nullptr) {
            return;
        }
        destroy(node->left);
        destroy(node->right);
        delete node;
    }
};

// 兼容项目目录和旧讨论中的类型名称。
template <typename T, typename Compare>
using TopKHeap = AvlRankTree<T, Compare>;

} // namespace weekend
