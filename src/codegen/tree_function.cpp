#include "codegen/tree_function.h"

#include <vector>

#include "codegen/literals.h"

static bool is_name_calculated(const NameTarget &target)
{
    const Range &range = target.area.range;
    if (target.kind == NameKind::Cells)
        return range.top == range.bottom && range.left == range.right;
    // a constant is one value, which comes first, then its signs, % and parentheses
    return target.constant[0].kind != NodeKind::Text;
}

bool is_calculated(const Directory &directory, const Tree &tree, int sheet, std::string &detail)
{
    bool calculated = true;
    detail.clear();
    // goes on after a refusal: a function comes after its arguments, and is what to name
    for (const Node &node : tree) {
        switch (node.kind) {
        case NodeKind::Number:
        case NodeKind::Boolean:
        case NodeKind::Error:
        case NodeKind::Cell:
        case NodeKind::Group:
        case NodeKind::Negate:
        case NodeKind::Plus:
        case NodeKind::Percent:
        case NodeKind::Power:
        case NodeKind::Multiply:
        case NodeKind::Divide:
        case NodeKind::Add:
        case NodeKind::Subtract: break;
        case NodeKind::Name: {
            Diagnostic problem;
            const NameTarget *target = find_name(directory, node, sheet, problem);
            if (!target || !is_name_calculated(*target))
                calculated = false;
            break;
        }
        case NodeKind::Call: detail = node.text; return false;
        case NodeKind::Text:
        case NodeKind::Range:
        case NodeKind::Empty:
        case NodeKind::Concat:
        case NodeKind::Equal:
        case NodeKind::NotEqual:
        case NodeKind::Less:
        case NodeKind::LessEqual:
        case NodeKind::Greater:
        case NodeKind::GreaterEqual: calculated = false; break;
        }
    }
    return calculated;
}

// the function of the runtime for an operator
static const char *operation(NodeKind kind)
{
    switch (kind) {
    case NodeKind::Negate: return "negate";
    case NodeKind::Percent: return "percent";
    case NodeKind::Power: return "power";
    case NodeKind::Multiply: return "multiply";
    case NodeKind::Divide: return "divide";
    case NodeKind::Add: return "add";
    case NodeKind::Subtract: return "subtract";
    default: return "";
    }
}

// nullptr when the name stands for a cell
static const Tree *constant_of(const Directory &directory, const Node &node, int sheet)
{
    Diagnostic problem;
    const NameTarget *target = find_name(directory, node, sheet, problem);
    return target && target->kind == NameKind::Constant ? &target->constant : nullptr;
}

std::string function_of(TreeFunctions &functions, const Directory &directory, const Tree &tree,
                        int sheet)
{
    auto written = functions.numbers.find(&tree);
    if (written != functions.numbers.end())
        return "f" + std::to_string(written->second);

    std::string parameters, body;
    std::vector<std::string> values(tree.size()); // what holds the value of each node
    int cells = 0;

    for (size_t i = 0; i < tree.size(); i++) {
        const Node &node = tree[i];
        const Tree *constant =
            node.kind == NodeKind::Name ? constant_of(directory, node, sheet) : nullptr;
        std::string value;

        if (node.kind == NodeKind::Group || node.kind == NodeKind::Plus) {
            values[i] = values[node.first];
            continue;
        }
        if (node.kind == NodeKind::Cell || (node.kind == NodeKind::Name && !constant)) {
            values[i] = "c" + std::to_string(cells);
            parameters += (cells++ == 0 ? "const Value &" : ", const Value &") + values[i];
            continue;
        }
        if (constant)
            // one level of calls at most: a constant names nothing
            value = function_of(functions, directory, *constant, sheet) + "()";
        else if (node.kind == NodeKind::Number)
            value_literal({ValueType::Number, node.number, ""}, value);
        else if (node.kind == NodeKind::Boolean)
            value_literal({ValueType::Boolean, node.number, ""}, value);
        else if (node.kind == NodeKind::Error)
            // the runtime has all those that a formula may hold
            value_literal({ValueType::Error, 0, node.text}, value);
        else {
            value = std::string(operation(node.kind)) + "(" + values[node.first];
            int second = tree[node.first].next;
            // the child of a sign or of % has no neighbour
            value += (second == -1 ? "" : ", " + values[second]) + ")";
        }
        values[i] = "t" + std::to_string(i);
        body += "    const Value " + values[i] + " = " + value + ";\n";
    }

    int number = functions.count++;
    functions.numbers[&tree] = number;
    std::string name = "f" + std::to_string(number);
    functions.text += "static Value " + name + "(" + parameters + ")\n{\n" + body +
                      "    return result(" + values.back() + ");\n}\n\n";
    return name;
}
