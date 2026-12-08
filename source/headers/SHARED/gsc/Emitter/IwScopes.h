#pragma once

enum class Abort : uint8_t {
    None,
    Continue,
    Break,
    Return
};

struct ScopeVar {
    std::string name;
    int         slot = 0;
    bool        init = false;
};

struct VarScope {
    Abort                 abort         = Abort::None;
    int                   breakLabel    = -1;
    int                   continueLabel = -1;
    size_t                created       = 0;
    size_t                shared        = 0;
    std::vector<ScopeVar> vars;

    int Find(size_t start, const std::string& name) const
    {
        for (size_t i = start; i < vars.size(); i++)
            if (vars[i].name == name)
                return (int)i;

        return -1;
    }

    void Move(size_t from, size_t to)
    {
        const ScopeVar moved = vars[from];

        vars.erase(vars.begin() + (ptrdiff_t)from);
        vars.insert(vars.begin() + (ptrdiff_t)to, moved);
    }

    void Transfer(VarScope& child) const
    {
        child.abort         = Abort::None;
        child.breakLabel    = breakLabel;
        child.continueLabel = continueLabel;

        for (size_t i = 0; (i < child.shared || i < created) && i < vars.size(); i++) {
            const int at = child.Find(i, vars[i].name);

            if (at < 0) {
                child.shared++;
                child.vars.insert(child.vars.begin() + (ptrdiff_t)i, vars[i]);
                continue;
            }

            child.Move((size_t)at, i);
            child.vars[i].init = vars[i].init;

            if (child.shared <= i)
                child.shared++;
        }

        child.created = created;
    }

    void Copy(VarScope& child) const
    {
        child.vars    = vars;
        child.created = created;
        child.shared  = 0;
    }

    void Append(const std::vector<VarScope*>& children)
    {
        if (children.empty())
            return;

        for (const ScopeVar& var : children[0]->vars) {
            bool everywhere = Find(0, var.name) < 0;

            for (size_t j = 1; j < children.size() && everywhere; j++)
                everywhere = children[j]->Find(0, var.name) >= 0;

            if (everywhere)
                vars.push_back(var);
        }
    }

    void Merge(const std::vector<VarScope*>& children)
    {
        for (VarScope* child : children) {
            child->shared = vars.size();

            for (size_t j = 0; j < vars.size(); j++) {
                const int at = child->Find(j, vars[j].name);

                if (at < 0)
                    child->vars.insert(child->vars.begin() + (ptrdiff_t)j, vars[j]);
                else
                    child->Move((size_t)at, j);
            }
        }
    }

    void Init(const VarScope& child)
    {
        created = child.created;

        for (size_t i = 0; i < created && i < vars.size(); i++)
            vars[i].init = true;
    }

    void Init(const std::vector<VarScope*>& children)
    {
        if (children.empty())
            return;

        size_t count = children[0]->shared;

        for (const VarScope* child : children)
            count = std::min(count, child->shared);

        created = count;

        for (size_t i = 0; i < count && i < vars.size(); i++) {
            bool everywhere = true;

            for (const VarScope* child : children)
                everywhere = everywhere && i < child->vars.size() && child->vars[i].init;

            if (everywhere)
                vars[i].init = true;
        }
    }
};

struct IncludedFile {
    std::string              path;
    std::vector<std::string> functions;
};
