<?php

require_once __DIR__."/vendor/autoload.php";

$fn = #[Async] function () {
    return 1;
};


var_dump($fn);
// test();