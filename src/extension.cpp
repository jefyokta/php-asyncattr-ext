#include "phpx_ext.h"

BEGIN_EXTERN_C()
#include <zend_attributes.h>
#include <zend_closures.h>
#include <zend_exceptions.h>
#include <zend_interfaces.h>
END_EXTERN_C()

#define EXT_NAME "asyncattr"
#define EXT_VERSION "1.0.0"

namespace {

using ExecuteEx = void (*)(zend_execute_data *execute_data);

ExecuteEx previous_execute_ex = nullptr;

bool has_async_attribute(const zend_function *function) {
    return function != nullptr && function->common.attributes != nullptr &&
           zend_get_attribute_str(function->common.attributes, "async", sizeof("async") - 1) != nullptr;
}
bool is_unsupported_for_async(const zend_function *function, zend_string **reason) {
    if (function->common.fn_flags & ZEND_ACC_GENERATOR) {
        *reason = zend_string_init(
            "#[Async] cannot be applied to generator functions (functions using yield)",
            sizeof("#[Async] cannot be applied to generator functions (functions using yield)") - 1,
            0);
        return true;
    }

    const uint32_t num_args = function->common.num_args;
    zend_arg_info *arg_info = function->common.arg_info;
    for (uint32_t i = 0; i < num_args; ++i) {
        if (ZEND_ARG_SEND_MODE(&arg_info[i])) {
            *reason = zend_string_init(
                "#[Async] cannot be applied to functions with by-reference parameters",
                sizeof("#[Async] cannot be applied to functions with by-reference parameters") - 1,
                0);
            return true;
        }
    }

    return false;
}

bool dispatch_as_asynchronous(zend_execute_data *execute_data) {
    zend_string *reason = nullptr;
    if (is_unsupported_for_async(execute_data->func, &reason)) {
        zend_throw_error(nullptr, "%s", ZSTR_VAL(reason));
        zend_string_release(reason);
        return false;
    }

    zend_string *class_name = zend_string_init(
        "JefyOkta\\PhpPromise\\Asynchronous", sizeof("JefyOkta\\PhpPromise\\Asynchronous") - 1, 0);
    zend_class_entry *asynchronous_ce = zend_lookup_class(class_name);
    zend_string_release(class_name);

    if (asynchronous_ce == nullptr) {
        zend_throw_error(nullptr, "#[Async] requires jefyokta/php-promise. Load Composer's autoloader first.");
        return false;
    }

    zval closure;
    zval wrapper;
    zval constructor_result;
    zval invoke_name;
    zval *this_ptr = Z_TYPE(execute_data->This) == IS_OBJECT ? &execute_data->This : nullptr;

    zend_create_closure(
        &closure,
        execute_data->func,
        execute_data->func->common.scope,
        zend_get_called_scope(execute_data),
        this_ptr);

    object_init_ex(&wrapper, asynchronous_ce);
    ZVAL_UNDEF(&constructor_result);
    zend_call_method_with_1_params(
        Z_OBJ(wrapper), asynchronous_ce, nullptr, "__construct", &constructor_result, &closure);
    zval_ptr_dtor(&closure);

    if (!Z_ISUNDEF(constructor_result)) {
        zval_ptr_dtor(&constructor_result);
    }
    if (EG(exception)) {
        zval_ptr_dtor(&wrapper);
        return false;
    }

    const uint32_t argc = ZEND_CALL_NUM_ARGS(execute_data);
    std::vector<zval> args(argc);
    for (uint32_t i = 0; i < argc; ++i) {
        ZVAL_COPY(&args[i], ZEND_CALL_ARG(execute_data, i + 1));
    }

    zval promise;
    ZVAL_STRING(&invoke_name, "__invoke");
    ZVAL_UNDEF(&promise);
    const zend_result status = call_user_function(
        EG(function_table), &wrapper, &invoke_name, &promise, argc, args.data());
    zval_ptr_dtor(&invoke_name);
    for (zval &arg : args) {
        zval_ptr_dtor(&arg);
    }
    zval_ptr_dtor(&wrapper);

    if (status != SUCCESS || EG(exception)) {
        if (!Z_ISUNDEF(promise)) {
            zval_ptr_dtor(&promise);
        }
        return false;
    }

    if (execute_data->return_value != nullptr) {
        ZVAL_COPY_VALUE(execute_data->return_value, &promise);
    } else {
        zval_ptr_dtor(&promise);
    }
    return true;
}

void ZEND_FASTCALL async_attr_execute_ex(zend_execute_data *execute_data) {
    const bool is_closure = (execute_data->func->common.fn_flags & ZEND_ACC_CLOSURE) != 0;

    if (!is_closure && has_async_attribute(execute_data->func)) {
        if (!dispatch_as_asynchronous(execute_data) && !EG(exception) &&
            execute_data->return_value != nullptr) {
            ZVAL_NULL(execute_data->return_value);
        }
        return;
    }

    previous_execute_ex(execute_data);
}

} // namespace

using namespace php;

PHPX_EXTENSION() {
    auto *extension = new php::Extension(EXT_NAME, EXT_VERSION);

    extension->onStart = [extension]() noexcept {
        auto *async = new php::Class("Async");
        extension->registerClass(async);

        zend_attribute *attribute = zend_add_class_attribute(
            async->ptr(), zend_string_init_interned("Attribute", sizeof("Attribute") - 1, 1), 1);
        ZVAL_LONG(&attribute->args[0].value, ZEND_ATTRIBUTE_TARGET_FUNCTION | ZEND_ATTRIBUTE_TARGET_METHOD);

        previous_execute_ex = zend_execute_ex;
        zend_execute_ex = async_attr_execute_ex;
    };

    extension->onShutdown = [](void) noexcept {
        if (zend_execute_ex == async_attr_execute_ex) {
            zend_execute_ex = previous_execute_ex;
        }
    };

    extension->info({EXT_NAME " support", "enabled"}, {{"version", EXT_VERSION}});

    return extension;
}