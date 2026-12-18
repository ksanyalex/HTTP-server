dofile("benchmarks/report.lua")

local created = {}
local next_id = 0
local headers = {
    ["Content-Type"] = "application/json"
}

function setup(thread)
    next_id = next_id + 1
    thread:set("worker_id", next_id)
end

function init(args)
    math.randomseed(3000 + worker_id)
end

function request()
    local operation = math.random(1, 100)
    local id = math.random(1, 100)
    local path = "/items/" .. id

    if operation <= 10 then
        return wrk.format("GET", "/health")

    elseif operation <= 20 then
        return wrk.format(
            "GET", "/items?offset=0&limit=10"
        )

    elseif operation <= 50 then
        return wrk.format("GET", path)

    elseif operation <= 70 then
        return wrk.format(
            "POST",
            "/items",
            headers,
            '{"name":"Mixed item","value":0}'
        )

    elseif operation <= 80 then
        return wrk.format(
            "PUT", path, headers,
            '{"name":"Updated","value":100}'
        )

    elseif operation <= 90 then
        return wrk.format(
            "PATCH", path, headers,
            '{"value":200}'
        )

    elseif operation <= 95 then
        if #created == 0 then
            return wrk.format(
                "POST", "/items", headers,
                '{"name":"Mixed item","value":0}'
            )
        end

        local delete_id = table.remove(created)

        return wrk.format(
            "DELETE", "/items/" .. delete_id
        )

    else
        return wrk.format(
            "POST",
            path .. "/increment",
            headers,
            '{"delta":1}'
        )
    end
end

function response(status, headers, body)
    if status == 201 then
        local id = body:match('"id"%s*:%s*(%d+)')

        if id then
            created[#created + 1] = id
        end
    end
end