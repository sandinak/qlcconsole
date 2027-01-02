/*
  Q Light Controller Plus
  randomfillsingle.js

  Copyright (c) David Garyga

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.
*/

// Development tool access
var testAlgo;

(
    /**
     * This algorithm produces RGB maps where exactly one pixel is lit at a time
     * on a single map (=step). The pixel is chosen at random for each step, ensuring
     * that each pixel appears exactly once per round ($width * $height steps).
     */
    function()
    {
        var algo = new Object;
        algo.apiVersion = 1;
        algo.name = "Random Fill Single";
        algo.author = "David Garyga";
        algo.width = 0;
        algo.height = 0;

        var util = new Object;
        /**
         * The pixels of a map of size($width, $height) in a random order,
         * each of them once: pixel (x, y) is y * width + x.
         */
        util.createOrder = function(width, height)
        {
            var order = new Array(width * height);
            for (var i = 0; i < order.length; i++)
            {
                // Pixel i goes to a random place, the one there to the end
                var index = Math.floor(Math.random() * (i + 1));
                order[i] = order[index];
                order[index] = i;
            }

            return order;
        };

        /**
         * Create a black map of size($width, $height).
         */
        util.createMap = function(width, height)
        {
            var map = new Array(height);
            for (var y = 0; y < height; y++)
            {
                map[y] = new Array(width);
                for (var x = 0; x < width; x++)
                {
                    map[y][x] = 0;
                }
            }

            return map;
        };

        /**
         * The actual "algorithm" for this RGB script. Produces a map of
         * size($width, $height) each time it is called.
         *
         * @param step The step number that is requested (0 to (algo.rgbMapStepCount - 1))
         * @param rgb Tells the color requested by user in the UI.
         * @return A two-dimensional array[height][width].
         */
        algo.rgbMap = function(width, height, rgb, step)
        {
            // Create a new order only when attributes change to keep the
            // script running with as little extra overhead as possible.
            // Create a new one each new iteration of the loop so it does not look repetitive
            if (algo.width !== width || algo.height !== height || parseInt(step) === 0)
            {
                // ALL points are included exactly once. Only the order is
                // kept, not a map for each step: on a large grid those took
                // seconds to make.
                algo.order = util.createOrder(width, height);
                algo.width = width;
                algo.height = height;
            }

            var map = util.createMap(width, height);
            // Every pixel up to this step's is lit
            for (var i = 0; i <= step && i < algo.order.length; i++)
            {
                var pixel = algo.order[i];
                map[Math.floor(pixel / width)][pixel % width] = rgb;
            }

            return map;
        };

        /**
         * Tells RGB Matrix how many steps this algorithm produces with size($width, $height)
         *
         * @param width The width of the map
         * @param height The height of the map
         * @return Number of steps required for a map of size($width, $height)
         */
        algo.rgbMapStepCount = function(width, height)
        {
            // All pixels in the map must be used exactly once, each one separately
            // at a time. Therefore, the maximum number of steps produced by this
            // script on a 5 * 5 grid is 25.
            return width * height;
        };

        // Development tool access
        testAlgo = algo;

        return algo;
    }
)();
